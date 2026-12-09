#include "gx_api.h"

#include <string.h>

#include "gx_addr.h"
#include "gx_fifo.h"

/* The decomp's GX library (GXBump.c, GXGeometry.c): BP mask write, pending state flush. */
void __GXFlushTextureState(void);
void fn_8003458C(void);

/* GXTexObj fields as this file uses them: texture_filter is TX_SETMODE0, texture_lod
 * TX_SETMODE1, texture_size TX_SETIMAGE0, texture_address TX_SETIMAGE3 (GX address >> 5), all
 * without their register id. texture_flags: */
#define OBJ_MIPMAP 1u
#define OBJ_NOT_CI 2u /* no palette: GXLoadTexObj loads no TLUT */

#define FMT_C4 8u
#define FMT_C8 9u
#define FMT_C14X2 10u
#define TLUT_TMEM_BASE 0x80000u

/* Texture map n's BP registers: maps 0-3 at base + n, maps 4-7 at base + 0x20 + (n - 4). */
enum { BP_MODE0 = 0x80, BP_MODE1 = 0x84, BP_IMAGE0 = 0x88, BP_IMAGE1 = 0x8C, BP_IMAGE2 = 0x90, BP_IMAGE3 = 0x94,
       BP_TLUT = 0x98 };
enum { BP_SU_SSIZE = 0x30, BP_LOADTLUT0 = 0x64, BP_LOADTLUT1 = 0x65, BP_TEX_INVALIDATE = 0x66 };

static u32 field(u32 v, unsigned lo, unsigned n) { return (v >> lo) & ((1u << n) - 1); }

static u32 put(u32 v, unsigned lo, unsigned n, u32 x)
{
    u32 mask = ((1u << n) - 1) << lo;
    return (v & ~mask) | ((x << lo) & mask);
}

static void bp(unsigned reg, u32 value)
{
    fzgx_platform_gx_write_u8(GX_FIFO_CMD_LOAD_BP_REG);
    fzgx_platform_gx_write_u32((u32)reg << 24 | (value & 0xFFFFFF));
}

static unsigned map_reg(unsigned base, unsigned map) { return base + (map < 4 ? map : 0x20 + map - 4); }

/* Bytes of one tile and the tile size as shifts (texels 1 << sw by 1 << sh) of a texture or
 * copy format; 0 for an unknown format. */
static u32 tile_of(u32 format, u32 *sw, u32 *sh)
{
    switch (format) {
    case 0x00: case 0x08: case 0x0E: case 0x20: case 0x30: /* I4 C4 CMPR, copy R4 Z4: 4 bits */
        *sw = 3; *sh = 3;
        return 32;
    case 0x01: case 0x02: case 0x09: case 0x11: case 0x22: /* I8 IA4 C8 Z8, copy RA4 */
    case 0x27: case 0x28: case 0x29: case 0x2A: case 0x39: case 0x3A: /* copy A8 R8 G8 B8 Z8M Z8L */
        *sw = 3; *sh = 2;
        return 32;
    case 0x03: case 0x04: case 0x05: case 0x0A: case 0x13: /* IA8 RGB565 RGB5A3 C14X2 Z16 */
    case 0x23: case 0x2B: case 0x2C: case 0x3C: /* copy RA8 RG8 GB8 Z16L */
        *sw = 2; *sh = 2;
        return 32;
    case 0x06: case 0x16: /* RGBA8, Z24X8: two 32-byte halves per 4x4 tile */
        *sw = 2; *sh = 2;
        return 64;
    default:
        *sw = 0; *sh = 0;
        return 0;
    }
}

static u32 level_bytes(u32 tile, u32 sw, u32 sh, u32 w, u32 h)
{
    return ((w + (1u << sw) - 1) >> sw) * ((h + (1u << sh) - 1) >> sh) * tile;
}

u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mipmap, u8 levels)
{
    u32 sw, sh, tile = tile_of(format, &sw, &sh);
    u32 w = width, h = height;
    if (mipmap != 1) return level_bytes(tile, sw, sh, w, h);
    u32 total = 0;
    for (u32 i = 0; i < levels; i++) {
        total += level_bytes(tile, sw, sh, w, h);
        if (w == 1 && h == 1) break;
        w = w > 1 ? w >> 1 : 1;
        h = h > 1 ? h >> 1 : 1;
    }
    return total;
}

void __GetImageTileCount(u32 format, u16 width, u16 height, u32 *cols, u32 *rows, u32 *cmp)
{
    u32 sw, sh;
    tile_of(format, &sw, &sh);
    u32 w = width ? width : 1, h = height ? height : 1;
    *cols = (w + (1u << sw) - 1) >> sw;
    *rows = (h + (1u << sh) - 1) >> sh;
    *cmp = (format == 0x06 || format == 0x16) ? 2 : 1;
}

/* Bytes the object's image covers, every mip level included (the range given an address). */
static u32 obj_bytes(const GXTexObj *obj)
{
    u32 levels = field(obj->texture_lod, 8, 8) / 16 + 1;
    return GXGetTexBufferSize((u16)(field(obj->texture_size, 0, 10) + 1), (u16)(field(obj->texture_size, 10, 10) + 1),
                              obj->texture_format, (obj->texture_flags & OBJ_MIPMAP) != 0, (u8)levels);
}

static void set_image(GXTexObj *obj, const void *image)
{
    obj->texture_address = fzgx_gx_addr(image, obj_bytes(obj)) >> 5;
}

void GXInitTexObj(GXTexObj *obj, void *image, u16 width, u16 height, GXTexFmt format, u32 wrap_s, u32 wrap_t,
                  GXBool mipmap)
{
    memset(obj, 0, sizeof *obj);
    u32 mode0 = put(0, 0, 2, wrap_s);
    mode0 = put(mode0, 2, 2, wrap_t);
    mode0 = put(mode0, 4, 1, 1); /* magnification linear */
    u32 fmt = (u32)format;
    int ci = fmt == FMT_C4 || fmt == FMT_C8 || fmt == FMT_C14X2;
    if (mipmap) {
        /* minification: linear between levels, except for palette formats (nearest level) */
        mode0 = put(mode0, 5, 3, ci ? 5 : 6);
        u32 big = width > height ? width : height, log2 = 0;
        while (big >>= 1) log2++;
        obj->texture_lod = put(0, 8, 8, log2 * 16); /* maximum LOD in 1/16 */
        obj->texture_flags |= OBJ_MIPMAP;
    } else {
        mode0 = put(mode0, 5, 3, 4); /* linear */
    }
    obj->texture_filter = mode0;
    obj->texture_size = put(put(put(0, 0, 10, width - 1u), 10, 10, height - 1u), 20, 4, fmt & 0xF);
    obj->texture_format = fmt;
    obj->texture_flags |= OBJ_NOT_CI;
    set_image(obj, image);
}

void GXInitTexObjCI(GXTexObj *obj, void *image, u16 width, u16 height, GXTexFmt format, u32 wrap_s, u32 wrap_t,
                    GXBool mipmap, u32 tlut_name)
{
    GXInitTexObj(obj, image, width, height, format, wrap_s, wrap_t, mipmap);
    obj->texture_flags &= (u8)~OBJ_NOT_CI;
    obj->tlut_name = tlut_name;
}

/* An LOD in 1/16 from 0 to 10. */
static u32 lod16(f32 lod)
{
    if (!(lod > 0.0f)) return 0;
    if (lod > 10.0f) lod = 10.0f;
    return (u32)(lod * 16.0f);
}

void GXInitTexObjLOD(GXTexObj *obj, GXTexFilter min_filter, GXTexFilter mag_filter, f32 min_lod, f32 max_lod,
                     f32 lod_bias, GXBool bias_clamp, GXBool edge_lod, GXAnisotropy max_aniso)
{
    /* GXTexFilter to the register's encoding: bit 2 linear within a level, bits 0-1 the mip mode
     * (0 none, 1 nearest level, 2 linear between levels) */
    static const u8 hw_min[6] = {0, 4, 1, 5, 2, 6};
    if (lod_bias < -4.0f) lod_bias = -4.0f;
    else if (lod_bias >= 4.0f) lod_bias = 3.99f;
    u32 mode0 = obj->texture_filter;
    mode0 = put(mode0, 4, 1, mag_filter == GX_LINEAR);
    mode0 = put(mode0, 5, 3, (u32)min_filter < 6 ? hw_min[min_filter] : 0);
    mode0 = put(mode0, 8, 1, !edge_lod);                    /* diagonal LOD, unless edge LOD */
    mode0 = put(mode0, 9, 8, (u32)(s32)(lod_bias * 32.0f)); /* s2.5 */
    mode0 = put(mode0, 17, 2, 0);
    mode0 = put(mode0, 19, 2, (u32)max_aniso);
    mode0 = put(mode0, 21, 1, bias_clamp != 0);
    obj->texture_filter = mode0;
    obj->texture_lod = put(put(obj->texture_lod, 0, 8, lod16(min_lod)), 8, 8, lod16(max_lod));
}

void fn_80036058(GXTexObj *obj, void *image) { set_image(obj, image); }

void fn_80036070(const GXTexObj *obj, u32 *image, u16 *width, u16 *height, u32 *format, u32 *wrap_s, u32 *wrap_t,
                 u8 *mipmap)
{
    *image = field(obj->texture_address, 0, 24) << 5;
    *width = GXGetTexObjWidth(obj);
    *height = GXGetTexObjHeight(obj);
    *format = obj->texture_format;
    *wrap_s = field(obj->texture_filter, 0, 2);
    *wrap_t = field(obj->texture_filter, 2, 2);
    *mipmap = (obj->texture_flags & OBJ_MIPMAP) != 0;
}

void *fn_800360D8(const GXTexObj *obj)
{
    return fzgx_gx_addr_host(field(obj->texture_address, 0, 24) << 5, 0);
}

u16 GXGetTexObjWidth(const GXTexObj *obj) { return (u16)(field(obj->texture_size, 0, 10) + 1); }

u16 GXGetTexObjHeight(const GXTexObj *obj) { return (u16)(field(obj->texture_size, 10, 10) + 1); }

u32 fn_80036104(const GXTexObj *obj) { return obj->texture_format; }

void fn_800361F0(const GXTexObj *obj, const GXTexRegion *region, GXTexMapID map)
{
    bp(map_reg(BP_MODE0, map), obj->texture_filter);
    bp(map_reg(BP_MODE1, map), obj->texture_lod);
    bp(map_reg(BP_IMAGE0, map), obj->texture_size);
    bp(map_reg(BP_IMAGE1, map), region->tmem_even);
    bp(map_reg(BP_IMAGE2, map), region->tmem_odd);
    bp(map_reg(BP_IMAGE3, map), obj->texture_address);
    if (!(obj->texture_flags & OBJ_NOT_CI)) {
        const GXTlutRegion *tlut = gx->tlutRegionCallback(obj->tlut_name);
        bp(map_reg(BP_TLUT, map), tlut->tlutObj.format);
    }
    gx->tImage0[map] = obj->texture_size;
    gx->tMode0[map] = obj->texture_filter;
    gx->dirtyState |= GX_DIRTY_SU_TEX;
    gx->bpSentNot = 0;
}

void GXLoadTexObj(const GXTexObj *obj, GXTexMapID map)
{
    fn_800361F0(obj, gx->texRegionCallback(obj, map), map);
}

void GXInvalidateTexAll(void)
{
    __GXFlushTextureState();
    bp(BP_TEX_INVALIDATE, 0x001000); /* the two halves of the texture cache */
    bp(BP_TEX_INVALIDATE, 0x001100);
    __GXFlushTextureState();
}

/* --- palettes and TMEM ------------------------------------------------------------------------ */

/* GXTlutObj: format holds TX_SETTLUT without its TMEM offset (format at bits 10-11), address
 * BP LOADTLUT0 with its register id (GX address >> 5), numEntries the entry count. */
void GXInitTlutObj(GXTlutObj *tlut, void *lut, u32 format, u16 entries)
{
    tlut->format = put(0, 10, 2, format);
    tlut->address = (u32)BP_LOADTLUT0 << 24 | (fzgx_gx_addr(lut, (size_t)entries * 2) >> 5 & 0xFFFFFF);
    tlut->numEntries = entries;
}

/* GXTlutRegion.unk0 is BP LOADTLUT1 with its register id: TMEM offset at bits 0-9, size in
 * 16-entry blocks at bits 10-20. */
void GXLoadTlut(const GXTlutObj *tlut, u32 name)
{
    GXTlutRegion *region = gx->tlutRegionCallback(name);
    __GXFlushTextureState();
    bp(BP_LOADTLUT0, tlut->address);
    bp(BP_LOADTLUT1, region->unk0);
    __GXFlushTextureState();
    region->tlutObj = *tlut;
    region->tlutObj.format = put(tlut->format, 0, 10, field(region->unk0, 0, 10));
}

/* TX_SETIMAGE1/2 value: TMEM address >> 5, cache width and height (3: 32 KiB, 4: 128 KiB,
 * 5: 512 KiB; 0: none). */
static u32 tmem_reg(u32 tmem, u32 size_code)
{
    return put(put(put(0, 0, 15, tmem >> 5), 15, 3, size_code), 18, 3, size_code);
}

/* GXTexCacheSize: 0 32 KiB, 1 128 KiB, 2 512 KiB, 3 none (odd bank only). */
static u32 cache_code(u32 size) { return size < 3 ? size + 3 : 0; }

void GXInitTexCacheRegion(GXTexRegion *region, GXBool is_32b_mipmap, u32 tmem_even, u32 size_even, u32 tmem_odd,
                          u32 size_odd)
{
    region->tmem_even = tmem_reg(tmem_even, cache_code(size_even));
    region->tmem_odd = tmem_reg(tmem_odd, cache_code(size_odd));
    region->enable = is_32b_mipmap;
    region->is_32bit = 1;
}

void GXInitTlutRegion(GXTlutRegion *region, u32 tmem, u32 size)
{
    region->unk0 = (u32)BP_LOADTLUT1 << 24 | put(put(0, 0, 10, (tmem - TLUT_TMEM_BASE) >> 9), 10, 11, size);
}

GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback callback)
{
    GXTexRegionCallback old = gx->texRegionCallback;
    gx->texRegionCallback = callback;
    return old;
}

GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback callback)
{
    GXTlutRegionCallback old = gx->tlutRegionCallback;
    gx->tlutRegionCallback = callback;
    return old;
}

/* GXInit's TMEM layout: map n caches 32 KiB in each bank, at n * 32 KiB (config 0) or n * 64 KiB
 * (config 1) from the bank's start (even bank at 0, odd bank at 512 KiB). */
void __GXSetTmemConfig(u32 config)
{
    u32 stride = config == 1 ? 0x10000u : 0x8000u;
    for (unsigned n = 0; n < 8; n++) {
        bp(map_reg(BP_IMAGE1, n), tmem_reg(n * stride, 3));
        bp(map_reg(BP_IMAGE2, n), tmem_reg(0x80000u + n * stride, 3));
    }
}

/* --- texture coordinate scales ---------------------------------------------------------------- */

/* SU_SSIZE/SU_TSIZE of coordinate `coord`: its map's size minus one, and the bias the rasteriser
 * needs for a repeating wrap. */
static void set_su_scale(unsigned map, unsigned coord)
{
    u32 image0 = gx->tImage0[map], mode0 = gx->tMode0[map];
    gx->suTs0[coord] = put(put(gx->suTs0[coord], 0, 16, field(image0, 0, 10)), 16, 1, field(mode0, 0, 2) == 1);
    gx->suTs1[coord] = put(put(gx->suTs1[coord], 0, 16, field(image0, 10, 10)), 16, 1, field(mode0, 2, 2) == 1);
    bp(BP_SU_SSIZE + 2 * coord, gx->suTs0[coord]);
    bp(BP_SU_SSIZE + 2 * coord + 1, gx->suTs1[coord]);
    gx->bpSentNot = 0;
}

/* Every coordinate a texture is read with, unless its scale is set by hand (tcsManEnab). */
void __GXSetSUTexRegs(void)
{
    if (gx->tcsManEnab == 0xFF) return;
    unsigned stages = field(gx->genMode, 10, 4) + 1, ind = field(gx->genMode, 16, 3);
    for (unsigned i = 0; i < ind; i++) {
        unsigned map = field(gx->iref, 6 * i, 3), coord = field(gx->iref, 6 * i + 3, 3);
        if (!(gx->tcsManEnab & (1u << coord))) set_su_scale(map, coord);
    }
    for (unsigned i = 0; i < stages; i++) {
        unsigned map = gx->texmapId[i] & ~0x100u;
        unsigned coord = field(gx->tref[i / 2], (i & 1) ? 15 : 3, 3);
        if (map != 0xFF && !(gx->tcsManEnab & (1u << coord)) && (gx->tevTcEnab & (1u << i)))
            set_su_scale(map, coord);
    }
}

/* --- display lists ---------------------------------------------------------------------------- */

static GXData g_saved; /* the shadow state a display list must not change */

void fn_8003887C(void *list, u32 size)
{
    if (gx->dirtyState) fn_8003458C();
    if (gx->dlSaveContext) memcpy(&g_saved, gx, sizeof g_saved);
    gx->inDispList = 1;
    fzgx_gx_fifo_begin_list(list, size);
}

u32 fn_80038944(void)
{
    if (gx->dirtyState) fn_8003458C();
    size_t n = fzgx_gx_fifo_end_list();
    if (gx->dlSaveContext) {
        u32 cp_enable = gx->cpEnable;
        memcpy(gx, &g_saved, sizeof g_saved);
        gx->cpEnable = cp_enable;
    }
    gx->inDispList = 0;
    return (u32)n;
}

/* The SDK also sends a flush primitive here when no vertex was sent since the last state change:
 * it drains the console's vertex cache, which the decoder does not have. */
/* A list up to this size goes into the stream as its commands, copied at the call: the decoder runs on its own thread, up to
 * a frame behind the game, and a list that the game rewrites meanwhile (the effects' small lists, 1,056 to 1,184 bytes in the
 * seven console decoder errors of 2026-12-09, each reading as noise) would be decoded as whatever it holds by then. The
 * console's GP is never that late. Bigger lists (course and model meshes) stay calls by address. */
#define DL_INLINE_MAX 16384u

static unsigned g_dl_inline_calls, g_dl_ref_calls;
static size_t g_dl_inline_bytes, g_dl_ref_bytes;

void fzgx_gx_dl_take_stats(unsigned *inline_calls, size_t *inline_bytes, unsigned *ref_calls, size_t *ref_bytes)
{
    *inline_calls = __atomic_exchange_n(&g_dl_inline_calls, 0, __ATOMIC_RELAXED);
    *inline_bytes = __atomic_exchange_n(&g_dl_inline_bytes, 0, __ATOMIC_RELAXED);
    *ref_calls = __atomic_exchange_n(&g_dl_ref_calls, 0, __ATOMIC_RELAXED);
    *ref_bytes = __atomic_exchange_n(&g_dl_ref_bytes, 0, __ATOMIC_RELAXED);
}

void GXCallDisplayList(void *list, u32 size)
{
    if (gx->dirtyState) fn_8003458C();
    if (size && size <= DL_INLINE_MAX && fzgx_gx_fifo_write_bytes(list, size)) {
        __atomic_add_fetch(&g_dl_inline_calls, 1, __ATOMIC_RELAXED);
        __atomic_add_fetch(&g_dl_inline_bytes, size, __ATOMIC_RELAXED);
        return;
    }
    __atomic_add_fetch(&g_dl_ref_calls, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&g_dl_ref_bytes, size, __ATOMIC_RELAXED);
    fzgx_platform_gx_write_u8(GX_FIFO_CMD_CALL_DL);
    fzgx_platform_gx_write_u32(fzgx_gx_addr(list, size));
    fzgx_platform_gx_write_u32(size);
}
