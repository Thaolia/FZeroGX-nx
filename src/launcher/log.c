#include "log.h"

#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include <switch.h>

/* No thread that logs waits for the SD: its line goes to a ring and a thread of the log's own writes it. When a write
 * takes the card hundreds of milliseconds, writers of their own would hold the render, decoder and game threads one
 * after the other, past the second the game gives the GPU before it resets itself (issue #3, end of a Grand Prix). */
enum { RING_BYTES = 256 * 1024, CHUNK_BYTES = 16 * 1024, LINE_BYTES = 1024 /* the vi line is about 700 characters */,
       WRITER_STACK = 0x8000, SLOW_MS = 100, SLOW_LINES = 20 };

static FILE *g_file;      /* written by the writer while it runs */
static Mutex g_lock;      /* the ring and the flags */
static CondVar g_more;
static Thread g_writer;
static unsigned char g_stack[WRITER_STACK] __attribute__((aligned(0x1000))); /* not the heap's: see the exit's check */
static bool g_running, g_quit;
static __thread bool t_writer;
static char g_ring[RING_BYTES];
static size_t g_tail, g_used;
static unsigned g_lost;   /* lines not taken because the ring was full */
static volatile unsigned g_count;

unsigned fzgx_log_count(void)
{
    return g_count;
}

static u64 now_ms(void) { return armTicksToNs(armGetSystemTick()) / 1000000u; }

static size_t stamp(char *line, size_t size)
{
    const u64 ms = now_ms();
    return (size_t)snprintf(line, size, "[%6llu.%03llu] ", (unsigned long long)(ms / 1000), (unsigned long long)(ms % 1000));
}

static size_t lost_note(char *line, size_t size)
{
    const size_t n = stamp(line, size);
    return n + (size_t)snprintf(line + n, size - n, "log: %u lines not written: the SD was not keeping up\n", g_lost);
}

static bool push(const char *bytes, size_t n) /* g_lock held */
{
    if (RING_BYTES - g_used < n) return false;
    const size_t head = (g_tail + g_used) % RING_BYTES, first = n < RING_BYTES - head ? n : RING_BYTES - head;
    memcpy(g_ring + head, bytes, first);
    memcpy(g_ring, bytes + first, n - first);
    g_used += n;
    return true;
}

static void put(const char *line, size_t n) /* g_lock held */
{
    if (g_lost) {
        char note[128];
        const size_t noted = lost_note(note, sizeof note);
        if (RING_BYTES - g_used < noted + n) {
            g_lost++;
            return;
        }
        push(note, noted);
        g_lost = 0;
    }
    if (!push(line, n)) g_lost++;
}

/* Whole lines from the ring to the file, up to a chunk of them; false when the ring is empty. Only the writer calls it,
 * or the thread that closes the log once there is no writer left. */
static bool write_next(void)
{
    static char chunk[CHUNK_BYTES];
    static unsigned slow;
    static u64 longest;
    mutexLock(&g_lock);
    size_t n = g_used < sizeof chunk ? g_used : sizeof chunk;
    const size_t first = n < RING_BYTES - g_tail ? n : RING_BYTES - g_tail;
    memcpy(chunk, g_ring + g_tail, first);
    memcpy(chunk + first, g_ring, n - first);
    if (n < g_used) /* a line is shorter than a chunk: there is an end of line to stop at */
        while (n && chunk[n - 1] != '\n') n--;
    g_tail = (g_tail + n) % RING_BYTES;
    g_used -= n;
    mutexUnlock(&g_lock);
    if (!n) return false;
    const u64 t0 = now_ms();
    fwrite(chunk, 1, n, g_file);
    fflush(g_file);
    const u64 took = now_ms() - t0;
    if (took < SLOW_MS) return true;
    if (took > longest) longest = took;
    if (++slow <= SLOW_LINES || slow % SLOW_LINES == 0) {
        /* Straight to the file: the ring is at its fullest after the write it would report. */
        char line[160];
        size_t len = stamp(line, sizeof line);
        len += (size_t)snprintf(line + len, sizeof line - len, "log: a write to the SD took %llu ms (%u of %d ms or more so far, "
                                "the longest %llu ms)\n", (unsigned long long)took, slow, SLOW_MS, (unsigned long long)longest);
        svcOutputDebugString(line, len);
        fwrite(line, 1, len, g_file);
        fflush(g_file);
    }
    return true;
}

static void writer(void *arg)
{
    (void)arg;
    t_writer = true;
    for (;;) {
        mutexLock(&g_lock);
        while (!g_used && !g_quit) condvarWait(&g_more, &g_lock);
        const bool done = !g_used && g_quit;
        mutexUnlock(&g_lock);
        if (done) return;
        write_next();
    }
}

void fzgx_log_open(const char *path)
{
    mutexLock(&g_lock);
    if (!g_file && (g_file = fopen(path, "w"))) {
        g_quit = false;
        g_tail = g_used = 0;
        g_lost = 0;
        if (!R_FAILED(threadCreate(&g_writer, writer, NULL, g_stack, sizeof g_stack, 0x2B, 0))) {
            g_running = !R_FAILED(threadStart(&g_writer));
            if (!g_running) threadClose(&g_writer);
        }
    }
    mutexUnlock(&g_lock);
}

/* Everything logged so far is in the file when this returns. release: give the writer thread's resources back, which
 * goes through the heap and so is left out on the way out of a fault (the heap may be what broke). */
static void close_log(bool release)
{
    mutexLock(&g_lock);
    const bool join = g_running && !t_writer; /* a fault of the writer's own thread: it cannot wait for itself */
    g_running = false;
    g_quit = true;
    condvarWakeAll(&g_more);
    mutexUnlock(&g_lock);
    if (join) {
        threadWaitForExit(&g_writer);
        if (release) threadClose(&g_writer);
    }
    if (!g_file) return;
    while (write_next()) {}
    mutexLock(&g_lock);
    if (g_lost) {
        char note[128];
        const size_t noted = lost_note(note, sizeof note);
        fwrite(note, 1, noted, g_file);
        g_lost = 0;
    }
    fclose(g_file);
    g_file = NULL;
    mutexUnlock(&g_lock);
}

void fzgx_log_close(void) { close_log(true); }

void fzgx_log_close_faulted(void) { close_log(false); }

void fzgx_log(const char *fmt, ...)
{
    char line[LINE_BYTES];
    const size_t n = stamp(line, sizeof line);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line + n, sizeof line - n - 1, fmt, ap);
    va_end(ap);
    size_t len = strlen(line);
    if (len == 0 || line[len - 1] != '\n') {
        line[len++] = '\n';
        line[len] = 0;
    }
    __atomic_add_fetch(&g_count, 1, __ATOMIC_RELAXED);
    svcOutputDebugString(line, len);
    mutexLock(&g_lock);
    if (g_file && g_running) {
        put(line, len);
        condvarWakeAll(&g_more);
    } else if (g_file && !g_quit) { /* no writer thread could be started: write here */
        fputs(line, g_file);
        fflush(g_file);
    }
    mutexUnlock(&g_lock);
}
