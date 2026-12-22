#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include "GLSafeRead.h"

GLSafeStatus gl_safe_open_regular(const char *path, long max_bytes, int *fd_out, long *size_out, int *err_out) {
    if (fd_out) *fd_out = -1;
    if (size_out) *size_out = 0;
    if (err_out) *err_out = 0;
    if (!path || path[0] == '\0' || !fd_out || !size_out || max_bytes < 0) return GL_SAFE_BAD_ARG;

    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0) {
        int e = errno;
        if (err_out) *err_out = e;
        return e == ENOENT ? GL_SAFE_MISS : GL_SAFE_UNREADABLE;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) { close(fd); return GL_SAFE_INVALID; }
    if (st.st_size < 0 || (long long)st.st_size > (long long)max_bytes) { close(fd); return GL_SAFE_INVALID; }
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0 || fcntl(fd, F_SETFL, fl & ~O_NONBLOCK) != 0) {
        int e = errno;
        if (err_out) *err_out = e;
        close(fd);
        return GL_SAFE_UNREADABLE;
    }
    *fd_out = fd;
    *size_out = (long)st.st_size;
    return GL_SAFE_OK;
}
