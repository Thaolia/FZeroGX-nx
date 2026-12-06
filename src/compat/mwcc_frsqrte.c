/*
 * __frsqrte for the game code outside MWCC: Gekko's 1/sqrt estimate, from the decomp's fzgx_frsqrte
 * (include/fzgx_ppcfp.h, a 32-entry table). The game refines the estimate with Newton steps and
 * its results (acos, pow, the sound code) depend on the estimate's exact bits: 1/sqrt(x) computed
 * in full precision, which this intrinsic returned before, is a different starting point.
 *
 * The table is Dolphin's measured frsqrte_expected (GPL-2.0-or-later). The owner of this port admitted it, and
 * nothing else from Dolphin (CLAUDE.md, 2026-12-05); it stays in the decomp's header and is only
 * called from here, so this file is kept out of mwcc_intrinsics.h, which every game unit includes.
 */
#include "fzgx_ppcfp.h"

f64 __frsqrte(f64 x);

f64 __frsqrte(f64 x)
{
    return fzgx_frsqrte(x);
}
