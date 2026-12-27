/* src/launcher/log.c on the host: the lines reach the file in order, and a card that takes its time never holds the
 * thread that logs (issue #3: the decoder sat in a log write while the game's one second for the GPU ran out). */
#include <assert.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "log.h"

enum { LINES = 2000 };

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec / 1e6;
}

static void stuck(int sig)
{
    (void)sig;
    static const char what[] = "test_log: FAIL: a thread that logs was held by the log's file\n";
    if (write(2, what, sizeof what - 1) < 0) _exit(2);
    _exit(1);
}

static char g_read[4 << 20];
static size_t g_read_bytes;

static void *drain(void *p)
{
    const int fd = *(int *)p;
    for (;;) {
        ssize_t n = read(fd, g_read + g_read_bytes, sizeof g_read - 1 - g_read_bytes);
        if (n <= 0) break;
        g_read_bytes += (size_t)n;
    }
    return NULL;
}

static void test_lines_reach_the_file_in_order(const char *dir, void (*end)(void))
{
    char path[300];
    snprintf(path, sizeof path, "%s/log.txt", dir);
    const unsigned before = fzgx_log_count();
    fzgx_log_open(path);
    for (int i = 0; i < 500; i++) fzgx_log("ordered %d", i);
    end();
    assert(fzgx_log_count() - before == 500);
    FILE *f = fopen(path, "r");
    assert(f);
    char line[1200];
    int next = 0, at;
    while (fgets(line, sizeof line, f)) {
        const char *s = strstr(line, "ordered ");
        assert(s && sscanf(s, "ordered %d", &at) == 1 && at == next);
        next++;
    }
    assert(next == 500);
    fclose(f);
    remove(path);
    fzgx_log("after close: dropped, not a fault");
}

static void test_a_card_that_takes_nothing_holds_no_caller(const char *dir)
{
    char path[300];
    snprintf(path, sizeof path, "%s/card.fifo", dir);
    assert(mkfifo(path, 0600) == 0);
    int fd = open(path, O_RDONLY | O_NONBLOCK); /* a reader that reads nothing yet: the pipe fills, writes then wait */
    assert(fd >= 0 && fcntl(fd, F_SETFL, 0) == 0);
    fzgx_log_open(path);

    static char filler[500];
    memset(filler, 'x', sizeof filler - 1);
    signal(SIGALRM, stuck);
    alarm(5);
    const double t0 = now_ms();
    for (int i = 0; i < LINES; i++) fzgx_log("held %d %s", i, filler);
    const double took = now_ms() - t0;
    alarm(0);
    assert(took < 500.0);

    usleep(300 * 1000); /* the card stays stuck: the write under way takes at least this */
    pthread_t reader;
    assert(pthread_create(&reader, NULL, drain, &fd) == 0);
    usleep(300 * 1000);
    fzgx_log("last line");
    fzgx_log_close();
    pthread_join(reader, NULL);
    close(fd);
    remove(path);

    /* what arrived is in order, what did not is counted, and the slow write is named */
    int received = 0, last = -1, dropped = 0, at, n;
    for (char *s = strtok(g_read, "\n"); s; s = strtok(NULL, "\n")) {
        const char *p;
        assert(s[0] == '['); /* whole lines only */
        if ((p = strstr(s, "held ")) && sscanf(p, "held %d", &at) == 1) {
            assert(at > last);
            last = at;
            received++;
        } else if ((p = strstr(s, "log: ")) && sscanf(p, "log: %d lines not written", &n) == 1 && strstr(p, "not written")) {
            dropped += n;
        }
    }
    assert(received > 0 && received + dropped == LINES);
    int slow = 0, ends = 0;
    for (size_t i = 0; i < g_read_bytes; i += strlen(g_read + i) + 1) {
        if (strstr(g_read + i, "a write to the SD took")) slow = 1;
        if (strstr(g_read + i, "last line")) ends = 1;
    }
    assert(slow && ends);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s/log.XXXXXX", dir);
    assert(mkdtemp(tmp));
    test_lines_reach_the_file_in_order(tmp, fzgx_log_close);
    test_lines_reach_the_file_in_order(tmp, fzgx_log_close_faulted); /* the way out of a crash */
    test_a_card_that_takes_nothing_holds_no_caller(tmp);
    rmdir(tmp);
    puts("test_log: OK");
    return 0;
}
