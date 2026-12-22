/* The game ID the NRO's game code was built from: the Makefile's FZGX_VERSION, "GFZE01" for the USA NRO and
 * "GFZP01" for the EUR one. A disc of another version would run this code on data it was not built for. */
#ifndef FZGX_BUILT_ID_H
#define FZGX_BUILT_ID_H

#ifdef FZGX_BUILT_GAME_ID
#define FZGX_BUILT_ID FZGX_BUILT_GAME_ID
#else
#define FZGX_BUILT_ID "GFZE01"
#endif

#endif
