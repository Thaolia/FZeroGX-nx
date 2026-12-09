/*
 * The port's GX functions: those whose decomp version cannot work on the Switch because they
 * store a pointer as a 32-bit physical address or drive the console's FIFO hardware. They
 * replace two decomp sources whole: dol/gx/GXTexture.c (texture objects, palettes, TMEM regions,
 * texture coordinate scales) and dol/gx/GXDisplayList.c (display lists). Registers go through the
 * FIFO sink (gx_fifo.c) in the console's format; addresses come from gx_addr.c. Shadow state is
 * the decomp's GXData (`gx`), shared with the decomp's GX library.
 *
 * Names are the SDK's; the decomp knows some by address only (fn_*), noted at each.
 */
#ifndef FZGX_GX_API_H
#define FZGX_GX_API_H

#include <dolphin/gx.h>
#include <dolphin/gx/GXPriv.h>

/* Texture objects (GXTexObj stays 32 bytes: the image is held as GX address >> 5). Formats,
 * wrap modes and filters are the SDK's values. */
void GXInitTexObj(GXTexObj *obj, void *image, u16 width, u16 height, GXTexFmt format, u32 wrap_s, u32 wrap_t,
                  GXBool mipmap);
void GXInitTexObjCI(GXTexObj *obj, void *image, u16 width, u16 height, GXTexFmt format, u32 wrap_s, u32 wrap_t,
                    GXBool mipmap, u32 tlut_name);
void GXInitTexObjLOD(GXTexObj *obj, GXTexFilter min_filter, GXTexFilter mag_filter, f32 min_lod, f32 max_lod,
                     f32 lod_bias, GXBool bias_clamp, GXBool edge_lod, GXAnisotropy max_aniso);
void fn_80036058(GXTexObj *obj, void *image); /* GXInitTexObjData */
/* GXGetTexObjAll: *image receives the GX address (the decomp's callers pass a u32). */
void fn_80036070(const GXTexObj *obj, u32 *image, u16 *width, u16 *height, u32 *format, u32 *wrap_s, u32 *wrap_t,
                 u8 *mipmap);
void *fn_800360D8(const GXTexObj *obj); /* GXGetTexObjData: the host pointer */
u16 GXGetTexObjWidth(const GXTexObj *obj);
u16 GXGetTexObjHeight(const GXTexObj *obj);
u32 fn_80036104(const GXTexObj *obj); /* GXGetTexObjFmt */
void fn_800361F0(const GXTexObj *obj, const GXTexRegion *region, GXTexMapID map); /* GXLoadTexObjPreLoaded */
void GXLoadTexObj(const GXTexObj *obj, GXTexMapID map);
u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, GXBool mipmap, u8 levels);
void __GetImageTileCount(u32 format, u16 width, u16 height, u32 *cols, u32 *rows, u32 *cmp);
void GXInvalidateTexAll(void);

/* Palettes and TMEM. */
void GXInitTlutObj(GXTlutObj *tlut, void *lut, u32 format, u16 entries);
void GXLoadTlut(const GXTlutObj *tlut, u32 name);
void GXInitTexCacheRegion(GXTexRegion *region, GXBool is_32b_mipmap, u32 tmem_even, u32 size_even, u32 tmem_odd,
                          u32 size_odd);
void GXInitTlutRegion(GXTlutRegion *region, u32 tmem, u32 size);
GXTexRegionCallback GXSetTexRegionCallback(GXTexRegionCallback callback);
GXTlutRegionCallback GXSetTlutRegionCallback(GXTlutRegionCallback callback);
void __GXSetTmemConfig(u32 config);
void __GXSetSUTexRegs(void);

/* Display lists. */
void fn_8003887C(void *list, u32 size); /* GXBeginDisplayList */
u32 fn_80038944(void);                  /* GXEndDisplayList: bytes recorded, 0 on overflow */
void GXCallDisplayList(void *list, u32 size);

/* The display list calls since the last call of this function, split into lists copied into the stream and lists called by
 * address, with their bytes. Safe from any thread. */
void fzgx_gx_dl_take_stats(unsigned *inline_calls, size_t *inline_bytes, unsigned *ref_calls, size_t *ref_bytes);

#endif
