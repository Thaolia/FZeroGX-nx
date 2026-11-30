/* Process-wide log: one writer to the SD file (the console FS gives a file one write handle at
 * a time) plus svcOutputDebugString, which reaches Ryujinx's log at once and survives an abort. */
#ifndef FZGX_LOG_H
#define FZGX_LOG_H

void fzgx_log_open(const char *path);
void fzgx_log_close(void);
void fzgx_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
