/*
 * CodeWarrior PowerPC intrinsics for the game code built by any other compiler.
 *
 * Force-included (-include) into every decomp translation unit of the port. Only the
 * intrinsics the decomp calls are defined (list and prototypes from the decomp's own local
 * declarations, e.g. `extern f64 __fabs(f64);`, which these definitions must match exactly).
 * No libc header is included: game code compiles against the decomp's headers, so only
 * compiler builtins are used.
 *
 * PowerPC bit numbering: bit 0 is the most significant bit of a 32-bit word. A mask from mb to
 * me (inclusive) wraps around when mb > me, as rlwinm/rlwnm/rlwimi define it.
 */
#ifndef FZGX_MWCC_INTRINSICS_H
#define FZGX_MWCC_INTRINSICS_H

#ifndef __MWERKS__

#define FZGX_INTRINSIC static inline __attribute__((always_inline, unused))

FZGX_INTRINSIC double __fabs(double x) { return __builtin_fabs(x); }
FZGX_INTRINSIC float __fabsf(float x) { return __builtin_fabsf(x); }
FZGX_INTRINSIC int __abs(int x) { return x < 0 ? -x : x; }

/* fmadds: a*b + c with a single rounding, to single precision. */
FZGX_INTRINSIC float __fmadds(float a, float b, float c) { return __builtin_fmaf(a, b, c); }

/* frsqrte is a 1/sqrt estimate (5 bits on Gekko) that callers refine with Newton steps; the
 * exact value is a valid estimate and converges at once. 0 gives +inf with the sign of the
 * zero, a negative number NaN, as on hardware. */
FZGX_INTRINSIC double __frsqrte(double x)
{
    if (x == 0.0) return __builtin_copysign(__builtin_inf(), x);
    return 1.0 / __builtin_sqrt(x);
}

/* cntlzw: leading zeros of a 32-bit word, 32 for 0. */
FZGX_INTRINSIC int __cntlzw(unsigned int x) { return x ? __builtin_clz(x) : 32; }

FZGX_INTRINSIC unsigned int fzgx_ppc_mask(int mb, int me)
{
    unsigned int from = 0xFFFFFFFFu >> (mb & 31);           /* bits mb..31 */
    unsigned int to = 0xFFFFFFFFu << (31 - (me & 31));      /* bits 0..me  */
    return (mb & 31) <= (me & 31) ? (from & to) : (from | to);
}

FZGX_INTRINSIC unsigned int fzgx_rotl32(unsigned int x, int n)
{
    n &= 31;
    return n ? (x << n) | (x >> (32 - n)) : x;
}

/* rlwinm rD, rS, sh, mb, me: rotate left by an immediate, then AND with the mask. */
FZGX_INTRINSIC int __rlwinm(int x, int sh, int mb, int me)
{
    return (int)(fzgx_rotl32((unsigned int)x, sh) & fzgx_ppc_mask(mb, me));
}

/* rlwnm: same with the rotation taken from a register (low 5 bits). */
FZGX_INTRINSIC int __rlwnm(int x, int sh, int mb, int me)
{
    return (int)(fzgx_rotl32((unsigned int)x, sh & 31) & fzgx_ppc_mask(mb, me));
}

/* rlwimi: insert the rotated source into the target under the mask. */
FZGX_INTRINSIC int __rlwimi(int target, int x, int sh, int mb, int me)
{
    unsigned int m = fzgx_ppc_mask(mb, me);
    return (int)((fzgx_rotl32((unsigned int)x, sh) & m) | ((unsigned int)target & ~m));
}

/* lwbrx/lhbrx load, stwbrx store, byte-reversed relative to the PowerPC's big-endian access:
 * they read and write little-endian data at base + offset, whatever the host order. */
FZGX_INTRINSIC unsigned int __lwbrx(void *base, int offset)
{
    const unsigned char *p = (const unsigned char *)base + offset;
    return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}

FZGX_INTRINSIC unsigned short __lhbrx(void *base, int offset)
{
    const unsigned char *p = (const unsigned char *)base + offset;
    return (unsigned short)(p[0] | (p[1] << 8));
}

FZGX_INTRINSIC void __stwbrx(unsigned int value, void *base, int offset)
{
    unsigned char *p = (unsigned char *)base + offset;
    p[0] = (unsigned char)value;
    p[1] = (unsigned char)(value >> 8);
    p[2] = (unsigned char)(value >> 16);
    p[3] = (unsigned char)(value >> 24);
}

/* dcbz zeroes the whole 32-byte cache block holding base + offset: code relies on it to clear
 * memory, so it is a real store here, of the same block. */
FZGX_INTRINSIC void __dcbz(void *base, int offset)
{
    unsigned long long addr = (unsigned long long)(__UINTPTR_TYPE__)((unsigned char *)base + offset);
    __builtin_memset((void *)(__UINTPTR_TYPE__)(addr & ~31ull), 0, 32);
}

/* dcbt is a prefetch hint. */
FZGX_INTRINSIC void __dcbt(void *base, int offset)
{
    __builtin_prefetch((unsigned char *)base + offset);
}

/* sync orders memory accesses (the SDK uses it around hardware and DMA buffers). */
FZGX_INTRINSIC void __sync(void) { __atomic_thread_fence(__ATOMIC_SEQ_CST); }

#undef FZGX_INTRINSIC

#endif /* !__MWERKS__ */

#endif
