#ifndef GL_SAFEREAD_H
#define GL_SAFEREAD_H
/* Pure C open+fstat guard for the store file (D-014). Host-tested (tests/test_saferead.c). */

typedef enum {
    GL_SAFE_OK = 0,     /* *fd_out is an open regular file, size within bounds */
    GL_SAFE_MISS,       /* ENOENT */
    GL_SAFE_UNREADABLE, /* other open() failure (EACCES, ELOOP from O_NOFOLLOW, ...) */
    GL_SAFE_INVALID,    /* not a regular file, fstat failed, size < 0 or > max_bytes */
    GL_SAFE_BAD_ARG     /* NULL/empty path, NULL out pointer, max_bytes < 0 */
} GLSafeStatus;

/*
 * Opens `path` read-only with O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK (a FIFO open returns at once
 * instead of blocking), requires a regular file of 0..max_bytes bytes, then clears O_NONBLOCK so
 * later read() calls behave normally. On OK the caller owns *fd_out and gets the size in
 * *size_out. On any other status no fd is left open and *fd_out is -1. err_out (optional) gets
 * errno for MISS/UNREADABLE, else 0.
 */
GLSafeStatus gl_safe_open_regular(const char *path, long max_bytes, int *fd_out, long *size_out, int *err_out);

#endif
