/*
 * REL modules in a statically linked port.
 *
 * On the console the game reads a REL file from the disc, OSLink relocates it in place, and the
 * game then calls the module's _prolog through the relocated header. The port links every module
 * into the executable instead: the REL file is still read (the game sizes its buffers from it),
 * OSLink identifies the module from the header's id, checks it against the registry of linked
 * modules and clears the bss the game allocated, and the entry points come from the registry
 * (fzgx_platform_module_entry), never from the 32-bit fields of the image (request M-008).
 *
 * Retail relinks a module at every entry into its mode (the game reads the REL again, OSLink
 * relocates it and zeroes its bss), so a module's variables start from their initial values each
 * time. In the port they live in the executable and would keep the last mode's values: the registry
 * gives the ranges of each module that retail relinks (fzgx_module.data_*, bss_*): OSLink copies
 * the initialised data at the module's first link and puts the copy back at every later one, and
 * zeroes the bss every time.
 *
 * Header fields are read byte by byte, big-endian, whatever the host order.
 */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "os_port.h"

#include <dolphin/os.h>

BOOL OSLink(OSModuleInfo *newModule, void *bss);
BOOL OSLinkFixed(OSModuleInfo *newModule, void *bss);
void OSReport(const char *msg, ...);

#define MAX_MODULES 32
#define MAX_LINKED 32
#define HDR_ID 0x00
#define HDR_VERSION 0x1C
#define HDR_BSS_SIZE 0x20
#define HDR_MIN_SIZE 0x40
#define HDR_FIX_SIZE 0x48 /* REL version 3 */
#define REL_MAX_VERSION 3

static const fzgx_module *g_registry[MAX_MODULES];
static int g_registered;

static void *g_snapshot[MAX_MODULES]; /* parallel to g_registry: a module's data at its first link */

static struct {
    const void *image;
    const fzgx_module *module;
} g_linked[MAX_LINKED];

static u32 be32(const unsigned char *p)
{
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

int fzgx_os_register_module(const fzgx_module *module)
{
    if (!module || module->id == 0) return -1;
    for (int i = 0; i < g_registered; i++)
        if (g_registry[i]->id == module->id) return g_registry[i] == module ? 0 : -1;
    if (g_registered == MAX_MODULES) return -1;
    g_registry[g_registered++] = module;
    /* The module's bss lies outside libnx's .bss (game_archive.py's linker script), which only the loader
     * zeroes: until its first link it would hold whatever the memory held before the NRO ran, which on the
     * console is not zero (Ryujinx loads into fresh memory). Retail has no such memory before the link;
     * zero it now so that every run starts alike. */
    unsigned char *bss = (unsigned char *)module->bss_begin;
    if (bss && (unsigned char *)module->bss_end > bss) memset(bss, 0, (size_t)((unsigned char *)module->bss_end - bss));
    return 0;
}

static const fzgx_module *find_by_id(u32 id)
{
    for (int i = 0; i < g_registered; i++)
        if (g_registry[i]->id == id) return g_registry[i];
    return NULL;
}

static void reset_module_data(const fzgx_module *m, const char *who)
{
    unsigned char *bss = (unsigned char *)m->bss_begin;
    if (bss && (unsigned char *)m->bss_end > bss) memset(bss, 0, (size_t)((unsigned char *)m->bss_end - bss));

    const unsigned char *begin = (const unsigned char *)m->data_begin, *end = (const unsigned char *)m->data_end;
    if (!begin || end <= begin) return;
    size_t size = (size_t)(end - begin);
    int i = 0;
    while (i < g_registered && g_registry[i] != m) i++;
    if (i == g_registered) return;
    if (!g_snapshot[i]) {
        g_snapshot[i] = malloc(size);
        if (!g_snapshot[i]) {
            OSReport("%s: no memory to keep module %u's initial data (%zu bytes)\n", who, m->id, size);
            return;
        }
        memcpy(g_snapshot[i], begin, size);
        OSReport("%s: module %u (%s): initial data of %zu bytes kept\n", who, m->id, m->name, size);
    } else {
        memcpy(m->data_begin, g_snapshot[i], size);
        OSReport("%s: module %u (%s): variables back to their initial values (%zu bytes of data)\n", who, m->id,
                 m->name, size);
    }
}

static BOOL link_module(OSModuleInfo *newModule, void *bss, const char *who)
{
    const unsigned char *h = (const unsigned char *)newModule;
    if (!h) return FALSE;
    u32 id = be32(h + HDR_ID), version = be32(h + HDR_VERSION);
    if (version == 0 || version > REL_MAX_VERSION) {
        OSReport("%s: module %u has REL version %u\n", who, id, version);
        return FALSE;
    }
    const fzgx_module *m = find_by_id(id);
    if (!m) {
        OSReport("%s: module %u is not linked into this build\n", who, id);
        return FALSE;
    }
    int slot = -1;
    for (int i = 0; i < MAX_LINKED; i++) {
        if (g_linked[i].image == newModule) {
            OSReport("%s: module %u (%s) is already linked\n", who, id, m->name);
            return FALSE;
        }
        if (slot < 0 && !g_linked[i].image) slot = i;
    }
    if (slot < 0) return FALSE;
    /* The SDK clears the bss buffer it is given; the module's own variables are already in the
     * executable, but the game may read this buffer back. */
    u32 bss_size = be32(h + HDR_BSS_SIZE);
    /* A bss inside the image (the loader read fixSize as 0) would clear the module's own header:
     * report it and keep the image. */
    const unsigned char *b = (const unsigned char *)bss;
    u32 fixed = version >= 3 ? be32(h + HDR_FIX_SIZE) : HDR_MIN_SIZE;
    if (b && b >= h && b < h + (fixed > HDR_MIN_SIZE ? fixed : HDR_MIN_SIZE)) {
        OSReport("%s: module %u's bss %p lies inside its image %p (fixSize %#x); not cleared\n", who, id,
                 bss, (void *)newModule, fixed);
    } else if (b && bss_size) {
        memset(bss, 0, bss_size);
    }
    reset_module_data(m, who);
    g_linked[slot].image = newModule;
    g_linked[slot].module = m;
    return TRUE;
}

BOOL OSLink(OSModuleInfo *newModule, void *bss)
{
    FZGX_TRACE("OSLink(%p, %p)", (void *)newModule, bss);
    return link_module(newModule, bss, "OSLink");
}

/* The SDK's OSSetStringTable (OSLink.c, which the port replaces): game_main.c hands it the module
 * name table read from the disc. The port names modules from its own registry, so the table is
 * not kept. */
void fn_8000DD68(void *table) { (void)table; }
BOOL OSLinkFixed(OSModuleInfo *newModule, void *bss)
{
    FZGX_TRACE("OSLinkFixed(%p, %p)", (void *)newModule, bss);
    return link_module(newModule, bss, "OSLinkFixed");
}

BOOL OSUnlink(OSModuleInfo *oldModule)
{
    for (int i = 0; i < MAX_LINKED; i++) {
        if (oldModule && g_linked[i].image == oldModule) {
            g_linked[i].image = NULL;
            g_linked[i].module = NULL;
            return TRUE;
        }
    }
    return FALSE;
}

fzgx_module_fn fzgx_platform_module_entry(const void *module_image, int which)
{
    for (int i = 0; i < MAX_LINKED; i++) {
        if (g_linked[i].image && g_linked[i].image == module_image) {
            const fzgx_module *m = g_linked[i].module;
            switch (which) {
            case FZGX_MODULE_PROLOG: return m->prolog;
            case FZGX_MODULE_EPILOG: return m->epilog;
            case FZGX_MODULE_UNRESOLVED: return m->unresolved;
            default: return NULL;
            }
        }
    }
    return NULL;
}
