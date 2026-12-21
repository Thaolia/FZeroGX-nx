/* The ordering table's node pool (ord_pool.c): its start, its size and the end of what this frame has allocated
 * (the game rewinds it every frame). -1 before the game has set up its work block. Standard types only. */
#ifndef FZGX_ORD_POOL_H
#define FZGX_ORD_POOL_H

int fzgx_ord_pool(const void **base, unsigned *size, const void **used);

#endif
