#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "gx_spec_keys.h"

static int g_fail;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); g_fail = 1; } } while (0)

#define WORDS 6

static int count_lines(const char *path)
{
    FILE *f = fopen(path, "r");
    int n = 0, c;
    if (!f) return -1;
    while ((c = fgetc(f)) != EOF) n += c == '\n';
    fclose(f);
    return n;
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    char dir[200], path[240];
    snprintf(dir, sizeof dir, "%s/spec_keys_%d", argv[1], (int)getpid());
    snprintf(path, sizeof path, "%s/tev_keys_new.txt", dir);
    remove(path);
    rmdir(dir);

    const uint32_t a[WORDS] = { 1, 0x8f8ea, 0, 0xffffffff, 7, 0 }, b[WORDS] = { 2, 3, 4, 5, 6, 7 };
    fzgx_spec_keys k;

    /* A missing file is empty; without make_dir a key cannot be written while the folder is missing. */
    fzgx_spec_keys_open(&k, path, WORDS);
    CHECK(k.n == 0 && !fzgx_spec_keys_has(&k, 0x1111));
    CHECK(!fzgx_spec_keys_add(&k, 0x1111, a, NULL) && k.n == 0);
    /* With it, the folder is made and the key written once. */
    CHECK(fzgx_spec_keys_add(&k, 0x2222222222222222ull, a, dir));
    CHECK(fzgx_spec_keys_has(&k, 0x2222222222222222ull) && k.n == 1 && k.appended == 1);
    CHECK(!fzgx_spec_keys_add(&k, 0x2222222222222222ull, a, dir) && count_lines(path) == 1);
    CHECK(fzgx_spec_keys_add(&k, 0x1111, b, dir) && count_lines(path) == 2);
    fzgx_spec_keys_close(&k);

    /* The line is the keys-file format: 16 hex digits of hash, then the words in hex. */
    FILE *f = fopen(path, "r");
    char line[200];
    CHECK(f && fgets(line, sizeof line, f) && !strcmp(line, "2222222222222222 1 8f8ea 0 ffffffff 7 0\n"));
    CHECK(f && fgets(line, sizeof line, f) && !strcmp(line, "0000000000001111 2 3 4 5 6 7\n"));
    if (f) fclose(f);

    /* The next run knows both and adds neither again. */
    fzgx_spec_keys_open(&k, path, WORDS);
    CHECK(k.n == 2 && fzgx_spec_keys_has(&k, 0x1111) && fzgx_spec_keys_has(&k, 0x2222222222222222ull) && !fzgx_spec_keys_has(&k, 0x3333));
    CHECK(!fzgx_spec_keys_add(&k, 0x1111, b, dir) && count_lines(path) == 2 && k.appended == 0);
    fzgx_spec_keys_close(&k);

    /* Damaged content is ignored, and the key after it is still read: a line cut short by a crash, a comment, words that
     * are not hex, a line of another word count, a line far longer than any key, a key with no newline at the end. */
    f = fopen(path, "w");
    fputs("# comment\n", f);
    fputs("aaaaaaaaaaaaaaaa 1 2 3\n", f);                       /* too few words */
    fputs("bbbbbbbbbbbbbbbb 1 2 3 4 5 6 7\n", f);                /* too many */
    fputs("cccccccccccccccc 1 2 3 4 5 zz\n", f);                 /* not hex */
    fputs("dddddddddddddddd 1 2 3 4 5 123456789\n", f);          /* a word of 9 digits */
    fputs("eeee 1 2 3 4 5 6\n", f);                              /* a short hash */
    for (int i = 0; i < 400; i++) fputs("ffffffffffffffff 1 2 3 4 5 6 ", f);   /* one very long line */
    fputs("\n", f);
    fputs("0123456789abcdef 1 2 3 4 5 6\n", f);                  /* good */
    fputs("0123456789abcdef 1 2 3 4 5 6\n", f);                  /* the same again: one entry */
    fputs("00000000000000aa 9 9 9 9 9 9", f);                    /* good, no newline */
    fclose(f);
    fzgx_spec_keys_open(&k, path, WORDS);
    CHECK(k.n == 2);
    CHECK(fzgx_spec_keys_has(&k, 0x0123456789abcdefull) && fzgx_spec_keys_has(&k, 0xaa));
    CHECK(!fzgx_spec_keys_has(&k, 0xaaaaaaaaaaaaaaaaull) && !fzgx_spec_keys_has(&k, 0xffffffffffffffffull) && !fzgx_spec_keys_has(&k, 0xeeee));
    fzgx_spec_keys_close(&k);

    /* A path too long for the structure switches the file off instead of writing somewhere else. */
    char longp[400];
    memset(longp, 'x', sizeof longp - 1);
    longp[sizeof longp - 1] = 0;
    fzgx_spec_keys_open(&k, longp, WORDS);
    CHECK(k.path[0] == 0 && !fzgx_spec_keys_add(&k, 5, a, NULL) && k.n == 0);
    fzgx_spec_keys_close(&k);

    /* Many keys, added in a scrambled order, stay findable (the set is kept sorted). */
    remove(path);
    fzgx_spec_keys_open(&k, path, WORDS);
    for (uint64_t i = 0; i < 1000; i++) CHECK(fzgx_spec_keys_add(&k, (i * 7919) % 1009 + 1, a, dir));
    CHECK(k.n == 1000 && count_lines(path) == 1000);
    for (uint32_t i = 1; i < k.n; i++) CHECK(k.hash[i - 1] < k.hash[i]);
    for (uint64_t i = 0; i < 1000; i++) CHECK(fzgx_spec_keys_has(&k, (i * 7919) % 1009 + 1));
    fzgx_spec_keys_close(&k);
    fzgx_spec_keys_open(&k, path, WORDS);
    CHECK(k.n == 1000);
    fzgx_spec_keys_close(&k);

    remove(path);
    rmdir(dir);
    if (g_fail) return 1;
    puts("test_spec_keys: OK");
    return 0;
}
