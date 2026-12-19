/* Host tests for REL modules in a static link (src/platform/os/os_module.c), on synthetic
 * module headers. */
#include "os_port.h"

#include <dolphin/os.h>

#include <stdio.h>
#include <string.h>

BOOL OSLink(OSModuleInfo *newModule, void *bss);
BOOL OSLinkFixed(OSModuleInfo *newModule, void *bss);

static int failures;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int prolog_calls, epilog_calls;
static void prolog(void) { prolog_calls++; }
static void epilog(void) { epilog_calls++; }

static const fzgx_module TITLE = { 8, "title", prolog, epilog, NULL, NULL, NULL, NULL, NULL };
static const fzgx_module TITLE_TWIN = { 8, "other", prolog, epilog, NULL, NULL, NULL, NULL, NULL };
static const fzgx_module SAMPLE = { 18, "sample", prolog, NULL, NULL, NULL, NULL, NULL, NULL };

/* A module's variables: a relinked module (id 9) gets them back at every link after the first; a
 * module without a range (id 18, like retail's main_rel and boot stub) keeps what it has. */
static unsigned char g_vars[24] = { 1, 2, 3, 4, 5 };
static unsigned char g_zero[8];
static const fzgx_module WITH_DATA = { 9, "car_colchg", prolog, NULL, NULL, g_vars, g_vars + sizeof g_vars,
                                       g_zero, g_zero + sizeof g_zero };
static const fzgx_module EMPTY_RANGE = { 10, "sel", prolog, NULL, NULL, g_vars, g_vars, g_zero, g_zero };
/* A module the game has not linked yet: its bss is outside libnx's .bss, which the loader zeroes, so on the
 * console it starts with whatever the memory held. Registration zeroes it. */
static unsigned char g_unlinked_bss[16] = { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
static const fzgx_module UNLINKED = { 11, "unlinked", prolog, NULL, NULL, NULL, NULL, g_unlinked_bss,
                                      g_unlinked_bss + sizeof g_unlinked_bss };

static void put_be32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v;
}

/* A REL header as read from the disc: big-endian id, version and bss size; version 3 adds fixSize
 * (0x48) and is 0x4C bytes long. */
static void make_header(unsigned char *h, unsigned id, unsigned version, unsigned bss)
{
    memset(h, 0, 0x50);
    put_be32(h + 0x00, id);
    put_be32(h + 0x1C, version);
    put_be32(h + 0x20, bss);
    if (version >= 3) put_be32(h + 0x48, 0x4C);
}

int main(void)
{
    CHECK(fzgx_os_register_module(&TITLE) == 0);
    CHECK(fzgx_os_register_module(&TITLE) == 0);       /* same entry again: fine */
    CHECK(fzgx_os_register_module(&TITLE_TWIN) == -1);  /* id taken */
    CHECK(fzgx_os_register_module(&SAMPLE) == 0);
    static const fzgx_module NO_ID = { 0, "x", NULL, NULL, NULL, NULL, NULL, NULL, NULL };
    CHECK(fzgx_os_register_module(&NO_ID) == -1);

    _Alignas(32) unsigned char title[0x50], sample[0x50], unknown[0x50], bad[0x50];
    unsigned char bss[64];
    make_header(title, 8, 3, 48);
    make_header(sample, 18, 2, 0);
    make_header(unknown, 99, 3, 0);
    make_header(bad, 8, 4, 0);

    memset(bss, 0xAA, sizeof bss);
    CHECK(OSLink((OSModuleInfo *)title, bss));
    for (int i = 0; i < 48; i++) CHECK(bss[i] == 0);
    CHECK(bss[48] == 0xAA);                              /* only bssSize bytes */
    CHECK(!OSLink((OSModuleInfo *)title, bss));          /* already linked */
    CHECK(OSLinkFixed((OSModuleInfo *)sample, NULL));
    CHECK(!OSLink((OSModuleInfo *)unknown, NULL));       /* not in this build */
    CHECK(!OSLink((OSModuleInfo *)bad, NULL));           /* REL version 4 */
    CHECK(!OSLink(NULL, NULL));

    fzgx_module_fn f = fzgx_platform_module_entry(title, FZGX_MODULE_PROLOG);
    CHECK(f == prolog);
    if (f) f();
    CHECK(prolog_calls == 1);
    CHECK(fzgx_platform_module_entry(title, FZGX_MODULE_EPILOG) == epilog);
    CHECK(fzgx_platform_module_entry(title, FZGX_MODULE_UNRESOLVED) == NULL);
    CHECK(fzgx_platform_module_entry(title, 7) == NULL);
    CHECK(fzgx_platform_module_entry(sample, FZGX_MODULE_EPILOG) == NULL);
    CHECK(fzgx_platform_module_entry(unknown, FZGX_MODULE_PROLOG) == NULL);

    CHECK(OSUnlink((OSModuleInfo *)title));
    CHECK(!OSUnlink((OSModuleInfo *)title));
    CHECK(fzgx_platform_module_entry(title, FZGX_MODULE_PROLOG) == NULL);
    CHECK(OSLink((OSModuleInfo *)title, NULL));          /* linkable again */

    /* A bss inside the module's image (a loader that read fixSize as 0, M-052) is reported, and the
     * image is not cleared. */
    CHECK(OSUnlink((OSModuleInfo *)title));
    CHECK(OSLinkFixed((OSModuleInfo *)title, title));
    CHECK(title[3] == 8 && title[0x1F] == 3);            /* id and version still there */
    CHECK(fzgx_platform_module_entry(title, FZGX_MODULE_PROLOG) == prolog);
    (void)epilog_calls;

    /* Registration zeroes the bss of a module that was never linked. */
    CHECK(fzgx_os_register_module(&UNLINKED) == 0);
    {
        int dirty = 0;
        for (size_t i = 0; i < sizeof g_unlinked_bss; i++) dirty |= g_unlinked_bss[i];
        CHECK(dirty == 0);
    }

    /* Relinking puts a module's data back as it was at its first link. */
    _Alignas(32) unsigned char colchg[0x50], sel[0x50];
    make_header(colchg, 9, 3, 0);
    make_header(sel, 10, 3, 0);
    CHECK(fzgx_os_register_module(&WITH_DATA) == 0);
    CHECK(fzgx_os_register_module(&EMPTY_RANGE) == 0);
    CHECK(OSLink((OSModuleInfo *)colchg, NULL));
    CHECK(g_vars[0] == 1 && g_vars[4] == 5);             /* the first link keeps the initial values */
    g_zero[3] = 9;                                       /* the bss is zeroed at every link */
    g_vars[0] = 99;
    g_vars[23] = 7;
    CHECK(OSUnlink((OSModuleInfo *)colchg));
    CHECK(OSLink((OSModuleInfo *)colchg, NULL));
    CHECK(g_vars[0] == 1 && g_vars[4] == 5 && g_vars[23] == 0);
    CHECK(g_zero[3] == 0);
    CHECK(OSUnlink((OSModuleInfo *)colchg));
    g_vars[1] = 55;
    CHECK(OSLinkFixed((OSModuleInfo *)colchg, NULL));    /* OSLinkFixed restores it too */
    CHECK(g_vars[1] == 2);
    CHECK(OSLink((OSModuleInfo *)sel, NULL));            /* an empty range changes nothing */
    CHECK(OSUnlink((OSModuleInfo *)sel));
    g_vars[2] = 77;
    CHECK(OSLink((OSModuleInfo *)sel, NULL));
    CHECK(g_vars[2] == 77);

    if (failures) {
        fprintf(stderr, "test_os_module: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_os_module: OK\n");
    return 0;
}
