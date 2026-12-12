#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <sys/iosupport.h>

#include <deko3d.h>
#include <switch.h>

#include "log.h"

#define FB_W 1280
#define FB_H 720
#define FB_NUM 2
#define CMD_MEM_SIZE 0x10000u
#define FENCE_STEP_NS 2000000000ull
#define FENCE_STEPS 5

typedef struct Renderer {
    ConsoleRenderer base;
    bool ready;
    DkDevice device;
    DkQueue queue;
    DkMemBlock image_mem, pixel_mem, cmd_mem;
    DkImage framebuffers[FB_NUM];
    DkSwapchain swapchain;
    DkCmdBuf cmdbuf;
    DkFence fence;
    bool fence_pending;
    unsigned frames;                /* presented since init; the first ones are logged */
    unsigned chars;                 /* glyphs drawn since the last present, for the log */
    uint32_t *pixels;               /* FB_W x FB_H, RGBA8, CPU-uncached */
    uint8_t glyphs[256][16 * 16];   /* 1 = ink, decoded from the console font */
    uint16_t tile_w, tile_h;
} Renderer;

static Renderer g_r;
static const devoptab_t *g_saved_stdout, *g_saved_stderr;
static bool g_open;
/* Each open starts from a copy of libnx's default console taken before its first use, so no
 * cursor or colour state carries over from the previous session. libnx also hooks stdout to the
 * console only on the first consoleInit: after a consoleExit, a second consoleInit leaves
 * stdout on whatever it was (stdnull), and only the init's own clear reached the screen. The
 * console's devices are therefore remembered at the first open and installed on every open. */
static PrintConsole g_pristine, g_console;
static bool g_have_pristine;
static const devoptab_t *g_console_stdout, *g_console_stderr;

/* RGBA8 in memory order R, G, B, A. */
#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16) | 0xFF000000u)
static const uint32_t PALETTE[3][8] = {
    { RGB(0, 0, 0), RGB(170, 40, 40), RGB(40, 170, 60), RGB(190, 160, 40),
      RGB(50, 80, 190), RGB(160, 60, 170), RGB(40, 160, 170), RGB(200, 200, 200) },
    { RGB(90, 90, 90), RGB(255, 85, 85), RGB(85, 255, 120), RGB(255, 230, 90),
      RGB(110, 150, 255), RGB(255, 110, 255), RGB(90, 240, 255), RGB(255, 255, 255) },
    { RGB(0, 0, 0), RGB(90, 20, 20), RGB(20, 90, 30), RGB(100, 85, 20),
      RGB(25, 40, 100), RGB(85, 30, 90), RGB(20, 85, 90), RGB(110, 110, 110) },
};

static void wait_fence(Renderer *r)
{
    if (!r->fence_pending) return;
    for (int step = 0; step < FENCE_STEPS; step++) {
        if (dkFenceWait(&r->fence, FENCE_STEP_NS) == DkResult_Success) {
            r->fence_pending = false;
            return;
        }
        fzgx_log("ui: fence wait step %d timed out", step + 1);
        if (dkQueueIsInErrorState(r->queue)) {
            fzgx_log("ui: GPU queue is in error state");
            break;
        }
    }
    r->fence_pending = false;
}

static void decode_font(Renderer *r, const ConsoleFont *font)
{
    /* 1 bpp, rows of ceil(w/8) bytes stored right to left, most significant bit first. */
    unsigned packed = (font->tileWidth + 7u) / 8u;
    unsigned count = font->numChars < 256 ? font->numChars : 256;
    memset(r->glyphs, 0, sizeof r->glyphs);
    for (unsigned t = 0; t < count; t++) {
        const uint8_t *tile = (const uint8_t *)font->gfx + (size_t)font->tileHeight * packed * t;
        for (unsigned y = 0; y < font->tileHeight && y < 16; y++) {
            const uint8_t *row = tile + packed * (y + 1u);
            uint8_t bits = 0;
            for (unsigned x = 0; x < font->tileWidth && x < 16; x++) {
                if ((x & 7u) == 0) bits = *--row;
                r->glyphs[t][y * 16 + x] = (bits & 0x80u) ? 1 : 0;
                bits <<= 1;
            }
        }
    }
}

static bool r_init(PrintConsole *con)
{
    Renderer *r = &g_r;
    if (r->ready) return true;
    if (con->font.tileWidth > 16 || con->font.tileHeight > 16 ||
        con->consoleWidth * con->font.tileWidth > FB_W || con->consoleHeight * con->font.tileHeight > FB_H) {
        fzgx_log("ui: console geometry does not fit %dx%d", FB_W, FB_H);
        return false;
    }
    r->tile_w = con->font.tileWidth;
    r->tile_h = con->font.tileHeight;
    decode_font(r, &con->font);

    DkDeviceMaker dm;
    dkDeviceMakerDefaults(&dm);
    r->device = dkDeviceCreate(&dm);

    DkQueueMaker qm;
    dkQueueMakerDefaults(&qm, r->device);
    qm.flags = DkQueueFlags_Graphics;
    r->queue = dkQueueCreate(&qm);

    DkImageLayoutMaker lm;
    dkImageLayoutMakerDefaults(&lm, r->device);
    lm.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent;
    lm.format = DkImageFormat_RGBA8_Unorm;
    lm.dimensions[0] = FB_W;
    lm.dimensions[1] = FB_H;
    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &lm);
    uint32_t align = dkImageLayoutGetAlignment(&layout);
    uint32_t fb_size = (uint32_t)((dkImageLayoutGetSize(&layout) + align - 1) & ~(uint64_t)(align - 1));

    /* One block for both framebuffers, one for the pixels, one for commands: never a block per
     * resource (the console refuses new blocks past ~1330). */
    DkMemBlockMaker mm;
    dkMemBlockMakerDefaults(&mm, r->device, FB_NUM * fb_size);
    mm.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    r->image_mem = dkMemBlockCreate(&mm);

    const DkImage *images[FB_NUM];
    for (int i = 0; i < FB_NUM; i++) {
        dkImageInitialize(&r->framebuffers[i], &layout, r->image_mem, (uint32_t)i * fb_size);
        images[i] = &r->framebuffers[i];
    }
    DkSwapchainMaker sm;
    dkSwapchainMakerDefaults(&sm, r->device, nwindowGetDefault(), images, FB_NUM);
    r->swapchain = dkSwapchainCreate(&sm);
    dkSwapchainSetSwapInterval(r->swapchain, 1);

    uint32_t pixel_bytes = (FB_W * FB_H * 4u + DK_MEMBLOCK_ALIGNMENT - 1) & ~(DK_MEMBLOCK_ALIGNMENT - 1);
    dkMemBlockMakerDefaults(&mm, r->device, pixel_bytes);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    r->pixel_mem = dkMemBlockCreate(&mm);
    r->pixels = dkMemBlockGetCpuAddr(r->pixel_mem);
    for (uint32_t i = 0; i < FB_W * FB_H; i++) r->pixels[i] = PALETTE[0][0];

    dkMemBlockMakerDefaults(&mm, r->device, CMD_MEM_SIZE);
    mm.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    r->cmd_mem = dkMemBlockCreate(&mm);
    DkCmdBufMaker cm;
    dkCmdBufMakerDefaults(&cm, r->device);
    r->cmdbuf = dkCmdBufCreate(&cm);
    dkCmdBufAddMemory(r->cmdbuf, r->cmd_mem, 0, CMD_MEM_SIZE);

    r->fence_pending = false;
    r->frames = 0;
    r->ready = true;
    fzgx_log("ui: deko3d up, %dx%d, %d framebuffers", FB_W, FB_H, FB_NUM);
    return true;
}

static void r_deinit(PrintConsole *con)
{
    (void)con;
    Renderer *r = &g_r;
    if (!r->ready) return;
    wait_fence(r);
    dkQueueWaitIdle(r->queue);
    dkQueueDestroy(r->queue);
    dkCmdBufDestroy(r->cmdbuf);
    dkSwapchainDestroy(r->swapchain);
    dkMemBlockDestroy(r->cmd_mem);
    dkMemBlockDestroy(r->pixel_mem);
    dkMemBlockDestroy(r->image_mem);
    dkDeviceDestroy(r->device);
    r->ready = false;
    r->pixels = NULL;
    fzgx_log("ui: deko3d released");
}

static void r_draw_char(PrintConsole *con, int x, int y, int c)
{
    Renderer *r = &g_r;
    if (!r->ready) return;
    int fg = con->fg & 7, bg = con->bg & 7;
    int fg_set = (con->flags & CONSOLE_COLOR_BOLD) ? 1 : (con->flags & CONSOLE_COLOR_FAINT) ? 2 : 0;
    uint32_t ink = PALETTE[fg_set][fg], paper = PALETTE[0][bg];
    if (con->flags & CONSOLE_COLOR_REVERSE) {
        uint32_t t = ink;
        ink = paper;
        paper = t;
    }
    wait_fence(r); /* the GPU may still be copying the previous frame out of this buffer */
    r->chars++;
    const uint8_t *g = r->glyphs[(unsigned)c & 0xFFu];
    uint32_t *dst = r->pixels + (size_t)y * r->tile_h * FB_W + (size_t)x * r->tile_w;
    for (unsigned gy = 0; gy < r->tile_h; gy++, dst += FB_W)
        for (unsigned gx = 0; gx < r->tile_w; gx++)
            dst[gx] = g[gy * 16 + gx] ? ink : paper;
}

static void r_scroll(PrintConsole *con)
{
    Renderer *r = &g_r;
    if (!r->ready) return;
    wait_fence(r);
    size_t x0 = (size_t)(con->windowX - 1) * r->tile_w;
    size_t w = (size_t)con->windowWidth * r->tile_w * 4u;
    size_t top = (size_t)(con->windowY - 1) * r->tile_h;
    size_t rows = (size_t)(con->windowHeight - 1) * r->tile_h;
    for (size_t y = 0; y < rows; y++)
        memmove(r->pixels + (top + y) * FB_W + x0, r->pixels + (top + y + r->tile_h) * FB_W + x0, w);
}

static void r_flush(PrintConsole *con)
{
    (void)con;
    Renderer *r = &g_r;
    if (!r->ready) return;
    bool trace = r->frames < 3;
    wait_fence(r);
    if (trace) fzgx_log("ui: frame %u acquire, %u glyphs drawn", r->frames, r->chars);
    r->chars = 0;
    int slot = dkQueueAcquireImage(r->queue, r->swapchain);
    if (trace) fzgx_log("ui: frame %u slot %d", r->frames, slot);
    dkCmdBufClear(r->cmdbuf);
    DkImageView view;
    dkImageViewDefaults(&view, &r->framebuffers[slot]);
    DkCopyBuf src = { dkMemBlockGetGpuAddr(r->pixel_mem), 0, 0 };
    DkImageRect rect = { 0, 0, 0, FB_W, FB_H, 1 };
    dkCmdBufCopyBufferToImage(r->cmdbuf, &src, &view, &rect, 0);
    dkCmdBufBarrier(r->cmdbuf, DkBarrier_Full, 0);
    dkQueueSubmitCommands(r->queue, dkCmdBufFinishList(r->cmdbuf));
    dkQueueSignalFence(r->queue, &r->fence, false);
    r->fence_pending = true;
    dkQueuePresentImage(r->queue, r->swapchain, slot);
    if (trace) fzgx_log("ui: frame %u presented", r->frames);
    r->frames++;
}

/* libnx asks for its console renderer through this weak function. */
ConsoleRenderer *getDefaultConsoleRenderer(void);
ConsoleRenderer *getDefaultConsoleRenderer(void)
{
    g_r.base.init = r_init;
    g_r.base.deinit = r_deinit;
    g_r.base.drawChar = r_draw_char;
    g_r.base.scrollWindow = r_scroll;
    g_r.base.flushAndSwap = r_flush;
    return &g_r.base;
}

bool fzgx_ui_open(void)
{
    if (g_open) return true;
    g_saved_stdout = devoptab_list[STD_OUT];
    g_saved_stderr = devoptab_list[STD_ERR];
    if (!g_have_pristine) {
        g_pristine = *consoleGetDefault();
        g_have_pristine = true;
    }
    g_console = g_pristine;
    PrintConsole *con = consoleInit(&g_console);
    if (!g_console_stdout) {
        g_console_stdout = devoptab_list[STD_OUT];
        g_console_stderr = devoptab_list[STD_ERR];
    }
    devoptab_list[STD_OUT] = g_console_stdout;
    devoptab_list[STD_ERR] = g_console_stderr;
    g_open = con != NULL && g_r.ready;
    if (!g_open) fzgx_log("ui: console init failed");
    return g_open;
}

void fzgx_ui_close(void)
{
    if (!g_open) return;
    consoleExit(&g_console);
    devoptab_list[STD_OUT] = g_saved_stdout;
    devoptab_list[STD_ERR] = g_saved_stderr;
    g_open = false;
}

void fzgx_ui_blit(const uint32_t *rgba)
{
    if (!g_open || !g_r.ready) return;
    wait_fence(&g_r);   /* the GPU may still be copying the previous frame out of this buffer */
    memcpy(g_r.pixels, rgba, (size_t)FB_W * FB_H * sizeof *rgba);
    r_flush(&g_console);
}

void fzgx_ui_present(void)
{
    if (!g_open) return;
    fflush(stdout); /* newlib buffers stdout: text without a newline would not be drawn yet */
    consoleUpdate(&g_console);
}
