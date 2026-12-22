#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "check.h"
#include "GLSafeRead.h"

static char dir[256];

static void path_of(char *out, size_t n, const char *name) { snprintf(out, n, "%s/%s", dir, name); }

static void make_file(const char *name, size_t len) {
    char p[300];
    path_of(p, sizeof p, name);
    FILE *f = fopen(p, "wb");
    if (!f) { printf("setup failed: %s\n", p); exit(2); }
    for (size_t i = 0; i < len; i++) fputc('x', f);
    fclose(f);
}

static GLSafeStatus run(const char *name, long max, long *size, int *err, int *fd) {
    char p[300];
    path_of(p, sizeof p, name);
    return gl_safe_open_regular(p, max, fd, size, err);
}

int main(void) {
    snprintf(dir, sizeof dir, "%s/glsaferead.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(dir)) { puts("mkdtemp failed"); return 2; }
    (void)zeroed; /* shared harness helper, unused here */
    long size = -1; int err = -1, fd = -1;
    char p[300];

    make_file("small", 10);
    CHECK(run("small", 100, &size, &err, &fd) == GL_SAFE_OK);
    CHECK(fd >= 0 && size == 10 && err == 0);
    if (fd >= 0) {
        CHECK((fcntl(fd, F_GETFL) & O_NONBLOCK) == 0); /* cleared after the S_ISREG check */
        char b[16]; CHECK(read(fd, b, sizeof b) == 10);
        CHECK((fcntl(fd, F_GETFD) & FD_CLOEXEC) != 0);
        close(fd);
    }

    make_file("empty", 0);
    CHECK(run("empty", 100, &size, &err, &fd) == GL_SAFE_OK && size == 0 && fd >= 0);
    if (fd >= 0) close(fd);

    make_file("exact", 100);
    CHECK(run("exact", 100, &size, &err, &fd) == GL_SAFE_OK && size == 100 && fd >= 0);
    if (fd >= 0) close(fd);

    make_file("over", 101);
    CHECK(run("over", 100, &size, &err, &fd) == GL_SAFE_INVALID);
    CHECK(fd == -1 && size == 0);

    CHECK(run("missing", 100, &size, &err, &fd) == GL_SAFE_MISS);
    CHECK(err == ENOENT && fd == -1);

    path_of(p, sizeof p, "subdir");
    CHECK(mkdir(p, 0700) == 0);
    CHECK(run("subdir", 100, &size, &err, &fd) == GL_SAFE_INVALID && fd == -1);

    {
        char target[300];
        path_of(target, sizeof target, "small");
        path_of(p, sizeof p, "link");
        CHECK(symlink(target, p) == 0);
        CHECK(run("link", 100, &size, &err, &fd) == GL_SAFE_UNREADABLE);
        CHECK(err == ELOOP && fd == -1);
    }

    /* FIFO: a blocking open() would hang forever; alarm turns a regression into a non-zero exit. */
    path_of(p, sizeof p, "fifo");
    CHECK(mkfifo(p, 0600) == 0);
    alarm(5);
    GLSafeStatus fs = run("fifo", 100, &size, &err, &fd);
    alarm(0);
    CHECK(fs == GL_SAFE_INVALID && fd == -1);

    if (geteuid() == 0) {
        puts("NOTE: running as root, chmod 000 UNREADABLE case SKIPPED");
    } else {
        make_file("locked", 5);
        path_of(p, sizeof p, "locked");
        CHECK(chmod(p, 0) == 0);
        CHECK(run("locked", 100, &size, &err, &fd) == GL_SAFE_UNREADABLE);
        CHECK(err == EACCES && fd == -1);
    }

    CHECK(gl_safe_open_regular(NULL, 100, &fd, &size, &err) == GL_SAFE_BAD_ARG);
    CHECK(gl_safe_open_regular("", 100, &fd, &size, &err) == GL_SAFE_BAD_ARG);
    path_of(p, sizeof p, "small");
    CHECK(gl_safe_open_regular(p, -1, &fd, &size, &err) == GL_SAFE_BAD_ARG);
    CHECK(gl_safe_open_regular(p, 100, NULL, &size, &err) == GL_SAFE_BAD_ARG);
    CHECK(gl_safe_open_regular(p, 100, &fd, NULL, &err) == GL_SAFE_BAD_ARG);
    CHECK(gl_safe_open_regular(p, 100, &fd, &size, NULL) == GL_SAFE_OK);
    if (fd >= 0) close(fd);

    /* cleanup */
    const char *names[] = {"small", "empty", "exact", "over", "link", "fifo", "locked"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) { path_of(p, sizeof p, names[i]); chmod(p, 0600); unlink(p); }
    path_of(p, sizeof p, "subdir"); rmdir(p);
    rmdir(dir);
    TEST_DONE();
}
