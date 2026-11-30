/* Port side of the ARAM layer: the 16 MiB of auxiliary memory, for the AX mixer (which reads
 * sample data from it as the DSP did) and for tests. The SDK functions are in ar.c. */
#ifndef FZGX_AR_PORT_H
#define FZGX_AR_PORT_H

#define FZGX_AR_SIZE 0x1000000u   /* the GameCube's 16 MiB; ARAM addresses are offsets into it */

unsigned char *fzgx_ar_memory(void);

#endif
