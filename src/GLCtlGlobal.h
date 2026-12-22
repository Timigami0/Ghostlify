#ifndef GL_CTL_GLOBAL_H
#define GL_CTL_GLOBAL_H

/*
 * The `--global` commands of ghostlifyctl, plus the exit codes and result mapping it shares
 * with its other commands. Plain C, so tests/test_store.c runs the same code. It lives in
 * src/ so the existing Makefile.host header wildcard tracks it. Include it ONLY from
 * tools/ghostlifyctl/main.m and tests/test_store.c.
 */
#include <stdio.h>
#include <string.h>
#include "GLStoreRoot.h"

/* GL_CTL_USAGE from gl_ctl_global means nothing was printed: the caller prints usage. */
enum { GL_CTL_OK = 0, GL_CTL_USAGE = 1, GL_CTL_REFUSED = 2, GL_CTL_RUNTIME = 3 };

static inline int gl_ctl_fail(FILE *err, int code, const char *what) {
    fprintf(err, "error=%s\n", what);
    return code;
}

static inline int gl_ctl_store_result(GLStoreResult r, int errnum, FILE *err) {
    switch (r) {
        case GL_STORE_HIT: return GL_CTL_OK;
        case GL_STORE_BAD_ARG: return gl_ctl_fail(err, GL_CTL_REFUSED, "id_or_argument_invalid");
        case GL_STORE_INVALID: return gl_ctl_fail(err, GL_CTL_REFUSED, "tuple_or_store_file_invalid");
        case GL_STORE_UNREADABLE:
            if (errnum != 0) fprintf(err, "error=store_io errno=%d\n", errnum);
            else fputs("error=store_io\n", err); /* the lookups do not expose errno */
            return GL_CTL_RUNTIME;
        case GL_STORE_MISS:
        default: return GL_CTL_OK;
    }
}

static inline void gl_ctl_print_profile(FILE *out, const GLProfile *p) {
    fprintf(out, "found=yes\nmachine=%s\nmarketing=%s\nmodel=%s\nos_version=%d.%d.%d\n",
            p->machine, p->marketing, p->model, p->os_major, p->os_minor, p->os_patch);
}

/* 1 if the arguments after the command select the shared profile. */
static inline int gl_ctl_is_global(const char *cmd, int argc, char *const *argv) {
    return (strcmp(cmd, "set") == 0 || strcmp(cmd, "get") == 0 || strcmp(cmd, "clear") == 0) &&
           argc > 0 && strcmp(argv[0], "--global") == 0;
}

/*
 * `<cmd> --global ...`; argc and argv are what follows --global. path is the store file (NULL
 * fails). Returns the exit code.
 */
static inline int gl_ctl_global(const char *cmd, int argc, char *const *argv, const char *path,
                                FILE *out, FILE *err) {
    int errnum = 0;
    if (strcmp(cmd, "set") == 0) {
        if (argc != 2) return GL_CTL_USAGE;
        GLStoreResult r = gl_root_write_global(path, argv[0], argv[1], &errnum);
        int rc = gl_ctl_store_result(r, errnum, err);
        if (rc == GL_CTL_OK) fputs("result=set\n", out);
        return rc;
    }
    if (strcmp(cmd, "get") == 0) {
        if (argc != 0) return GL_CTL_USAGE;
        GLProfile p;
        GLStoreResult r = gl_root_read_global(path, &p);
        if (r == GL_STORE_HIT) gl_ctl_print_profile(out, &p);
        else if (r == GL_STORE_MISS) fputs("found=no\n", out);
        return gl_ctl_store_result(r, 0, err);
    }
    if (strcmp(cmd, "clear") == 0) {
        if (argc != 0) return GL_CTL_USAGE;
        GLStoreResult r = gl_root_write_global(path, NULL, NULL, &errnum);
        int rc = gl_ctl_store_result(r, errnum, err);
        if (rc == GL_CTL_OK) fputs(r == GL_STORE_MISS ? "result=absent\n" : "result=cleared\n", out);
        return rc;
    }
    return GL_CTL_USAGE;
}

#endif
