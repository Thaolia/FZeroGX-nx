/* Shared between ax.c and mix.c: the lock that stands for the console's disabled interrupts around
 * voice parameter writes. It is recursive because the SDK's calls nest (a voice-drop callback run
 * by AXAcquireVoice calls MIX and AX functions). */
#ifndef FZGX_AX_INTERNAL_H
#define FZGX_AX_INTERNAL_H

void fzgx_ax_lock(void);
void fzgx_ax_unlock(void);

#endif
