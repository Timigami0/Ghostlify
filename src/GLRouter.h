#ifndef GL_ROUTER_H
#define GL_ROUTER_H

#include <stddef.h>
#include "GLProfile.h"

typedef enum {
    GL_ROUTE_PASS = 0, /* not handled: call the original function */
    GL_ROUTE_OK,       /* handled: value written */
    GL_ROUTE_NOMEM     /* sysctl: buffer too small; *oldlenp holds needed size; caller sets errno ENOMEM */
} GLRoute;

/* Formats "maj.min" or "maj.min.patch" (patch only when non-zero).
 * Returns the string length, or -1 if p/buf is NULL or buf is too small. */
int gl_format_version(const GLProfile *p, char *buf, size_t len);

/* MGCopyAnswer keys: "ProductType", "HWModelStr", "ProductVersion". */
GLRoute gl_router_mg_string(const GLProfile *p, const char *key, char *buf, size_t len);

/* sysctlbyname names: "hw.machine", "hw.model", "kern.osproductversion".
 * String semantics of sysctl(3). Never writes beyond *oldlenp. */
GLRoute gl_router_sysctl(const GLProfile *p, const char *name, void *oldp, size_t *oldlenp);

/* 1 if the profile OS version >= maj.min.patch (lexicographic), else 0. */
int gl_router_os_at_least(const GLProfile *p, long maj, long min, long patch);

/* Copies the machine string into a 256-byte utsname field, always NUL-terminated. */
void gl_router_uname_machine(const GLProfile *p, char *machine256);

#endif
