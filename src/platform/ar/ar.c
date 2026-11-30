/*
 * The SDK's AR and ARQ libraries for the port: ARAM is a 16 MiB host buffer, ARAM addresses are
 * offsets into it, and a "DMA" is a memcpy.
 *
 * AR keeps the SDK's stack allocator: ARAlloc pushes a block above the 16 KiB the SDK reserves for
 * the system, ARFree pops the last one, and the block lengths live in the array the game gives
 * ARInit. ARStartDMA copies at once, so ARGetDMAStatus never reports a transfer in progress.
 *
 * ARQ queues requests by priority (high first, FIFO within one), with the game's ARQRequest as the
 * queue node, as in the SDK. The request posted is serviced before ARQPostRequest returns, its
 * callback included, on the posting thread (the game thread, or the audio thread when the sound
 * engine streams from its AX callback). The game waits for ARQ callbacks by spinning on a flag the
 * callback clears, with no OS call in the loop (font.c, ghost.c, load.c, sasnd_core.c): a callback
 * left for a later pump, as DVD's are, would never run. A request posted from inside a callback is
 * queued and served by the same drain, after the requests of higher priority, so the priorities
 * still order chained transfers. One thread drains at a time; a post from another thread waits for
 * that drain, which serves its request too.
 */
#include <pthread.h>
#include <stdbool.h>
#include <string.h>

#include "ar_port.h"

#include <dolphin/ar.h>
#include <dolphin/arq.h>

void OSReport(const char *msg, ...);
void OSPanic(const char *file, int line, const char *msg, ...);

#define AR_SYSTEM_RESERVED 0x4000u   /* ARAM the SDK keeps for the system: user blocks start here */
#define ARQ_CHUNK_DEFAULT 4096u

static unsigned char g_aram[FZGX_AR_SIZE] __attribute__((aligned(32)));

static pthread_mutex_t g_ar_lock = PTHREAD_MUTEX_INITIALIZER;
static bool g_ar_init;
static u32 g_top;          /* next free ARAM offset */
static u32 *g_lengths;     /* the game's block-length stack */
static u32 g_free_entries;

static pthread_mutex_t g_q_lock = PTHREAD_MUTEX_INITIALIZER;     /* queues and drainer */
static pthread_mutex_t g_drain_lock = PTHREAD_MUTEX_INITIALIZER; /* one draining thread */
static struct { ARQRequest *head, *tail; } g_queue[2];           /* [ARQ_PRIORITY_LOW/HIGH] */
static bool g_draining;
static pthread_t g_drainer;
static u32 g_chunk = ARQ_CHUNK_DEFAULT;

unsigned char *fzgx_ar_memory(void) { return g_aram; }

/* --- AR ---------------------------------------------------------------------------------- */

u32 ARInit(u32 *stack_index_addr, u32 num_entries)
{
    pthread_mutex_lock(&g_ar_lock);
    if (!g_ar_init) {
        g_top = AR_SYSTEM_RESERVED;
        g_lengths = stack_index_addr;
        g_free_entries = num_entries;
        g_ar_init = true;
    }
    pthread_mutex_unlock(&g_ar_lock);
    return AR_SYSTEM_RESERVED;
}

u32 ARAlloc(u32 length)
{
    pthread_mutex_lock(&g_ar_lock);
    u32 block = g_top;
    if (!g_ar_init || g_free_entries == 0 || length > FZGX_AR_SIZE - g_top) {
        pthread_mutex_unlock(&g_ar_lock);
        OSPanic(__FILE__, __LINE__, "ARAlloc: no room for 0x%x bytes at 0x%x", length, block);
        return 0;
    }
    *g_lengths++ = length;
    g_free_entries--;
    g_top += length;
    pthread_mutex_unlock(&g_ar_lock);
    return block;
}

u32 ARFree(u32 *length)
{
    pthread_mutex_lock(&g_ar_lock);
    if (g_top == AR_SYSTEM_RESERVED) {
        pthread_mutex_unlock(&g_ar_lock);
        OSReport("ARFree: no block allocated\n");
        if (length) *length = 0;
        return AR_SYSTEM_RESERVED;
    }
    u32 freed = *--g_lengths;
    g_free_entries++;
    g_top -= freed;
    u32 top = g_top;
    pthread_mutex_unlock(&g_ar_lock);
    if (length) *length = freed;
    return top;
}

u32 ARGetDMAStatus(void) { return 0; }

void ARStartDMA(u32 type, uptr mainmem_addr, u32 aram_addr, u32 length)
{
    if (aram_addr > FZGX_AR_SIZE || length > FZGX_AR_SIZE - aram_addr) {
        OSReport("ARStartDMA: ARAM range 0x%x+0x%x is outside ARAM, ignored\n", aram_addr, length);
        return;
    }
    void *main = (void *)mainmem_addr;
    if (type == ARAM_DIR_MRAM_TO_ARAM) memcpy(g_aram + aram_addr, main, length);
    else memcpy(main, g_aram + aram_addr, length);
}

/* --- ARQ --------------------------------------------------------------------------------- */

void ARQInit(void)
{
    pthread_mutex_lock(&g_q_lock);
    g_queue[0].head = g_queue[0].tail = g_queue[1].head = g_queue[1].tail = NULL;
    g_chunk = ARQ_CHUNK_DEFAULT;
    pthread_mutex_unlock(&g_q_lock);
}

/* Returns the size asked for (retail returned it only when it had to round up). */
u32 ARQSetChunkSize(u32 size)
{
    pthread_mutex_lock(&g_q_lock);
    g_chunk = (size + 31u) & ~31u;
    pthread_mutex_unlock(&g_q_lock);
    return size;
}

u32 ARQGetChunkSize(void)
{
    pthread_mutex_lock(&g_q_lock);
    u32 chunk = g_chunk;
    pthread_mutex_unlock(&g_q_lock);
    return chunk;
}

static ARQRequest *pop_best(void)
{
    for (int p = ARQ_PRIORITY_HIGH; p >= ARQ_PRIORITY_LOW; p--) {
        ARQRequest *r = g_queue[p].head;
        if (r) {
            g_queue[p].head = r->next;
            if (!r->next) g_queue[p].tail = NULL;
            r->next = NULL;
            return r;
        }
    }
    return NULL;
}

/* Main-memory addresses keep all their bits; an ARAM address is 32-bit whatever the caller's
 * prototype left in the upper half of the register. */
static void transfer(const ARQRequest *r)
{
    if (r->type == ARQ_TYPE_MRAM_TO_ARAM) ARStartDMA(ARAM_DIR_MRAM_TO_ARAM, r->source, (u32)r->dest, r->length);
    else ARStartDMA(ARAM_DIR_ARAM_TO_MRAM, r->dest, (u32)r->source, r->length);
}

void ARQPostRequest(ARQRequest *request, u32 owner, u32 type, u32 priority, uptr source, uptr dest,
                    u32 length, ARQCallback callback)
{
    request->next = NULL;
    request->owner = owner;
    request->type = type;
    request->priority = priority;
    request->source = source;
    request->dest = dest;
    request->length = length;
    request->callback = callback;

    u32 p = priority ? ARQ_PRIORITY_HIGH : ARQ_PRIORITY_LOW;
    pthread_mutex_lock(&g_q_lock);
    if (g_queue[p].tail) g_queue[p].tail->next = request;
    else g_queue[p].head = request;
    g_queue[p].tail = request;
    bool nested = g_draining && pthread_equal(g_drainer, pthread_self());
    pthread_mutex_unlock(&g_q_lock);
    if (nested) return;   /* posted by a callback: the drain running below us serves it */

    pthread_mutex_lock(&g_drain_lock);
    pthread_mutex_lock(&g_q_lock);
    g_draining = true;
    g_drainer = pthread_self();
    for (;;) {
        ARQRequest *r = pop_best();
        pthread_mutex_unlock(&g_q_lock);
        if (!r) break;
        transfer(r);
        if (r->callback) r->callback((uptr)r);
        pthread_mutex_lock(&g_q_lock);
    }
    pthread_mutex_lock(&g_q_lock);
    g_draining = false;
    pthread_mutex_unlock(&g_q_lock);
    pthread_mutex_unlock(&g_drain_lock);
}
