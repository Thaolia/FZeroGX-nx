/* CPU sampling profiler (debug option cpu_profile; see nx_cpuprof.c): where the game, decode and render threads spend their time. */
#ifndef FZGX_NX_CPUPROF_H
#define FZGX_NX_CPUPROF_H

#include <switch.h>

/* A thread given as INVALID_HANDLE is skipped. */
void fzgx_cpuprof_start(Handle game, Handle decode, Handle render);
void fzgx_cpuprof_stop(void);
/* The sampling thread's handle, INVALID_HANDLE when it is not running. */
Handle fzgx_cpuprof_thread(void);

#endif
