/* Keeping the logs of several runs (debug option keep_logs): before a run opens fzerogx.log, the previous one is renamed
 * fzerogx.log.1, then .2, .3 ... so that a session of tests leaves one file a run, oldest first. */
#ifndef FZGX_LOG_ROTATE_H
#define FZGX_LOG_ROTATE_H

#include <stddef.h>

/* Renames `path` to path.N, N the lowest number not used yet. A log smaller than min_bytes (a visit to the menu that never
 * started the game) is not kept: the new log overwrites it. With max_keep files already there the oldest goes and the others
 * move down one number, so the newest kept is always path.max_keep. Returns the number given, 0 if nothing was kept (no file,
 * too small, or the rename failed). */
int fzgx_log_rotate(const char *path, int max_keep, size_t min_bytes);

#endif
