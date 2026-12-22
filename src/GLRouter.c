#include "GLRouter.h"
#include <stdio.h>
#include <string.h>

int gl_format_version(const GLProfile *p, char *buf, size_t len) {
    if (!p || !buf || len == 0) return -1;
    int n;
    if (p->os_patch != 0)
        n = snprintf(buf, len, "%d.%d.%d", p->os_major, p->os_minor, p->os_patch);
    else
        n = snprintf(buf, len, "%d.%d", p->os_major, p->os_minor);
    if (n < 0 || (size_t)n >= len) { buf[0] = '\0'; return -1; }
    return n;
}

/* Resolves a key to a string in tmp (size len). Returns 1 if the key is known. */
static int lookup(const GLProfile *p, const char *machine_key, const char *model_key,
                  const char *version_key, const char *key, const char **s,
                  char *vbuf, size_t vlen) {
    if (strcmp(key, machine_key) == 0) { *s = p->machine; return 1; }
    if (strcmp(key, model_key) == 0) { *s = p->model; return 1; }
    if (strcmp(key, version_key) == 0) {
        if (gl_format_version(p, vbuf, vlen) < 0) return 0;
        *s = vbuf;
        return 1;
    }
    return 0;
}

GLRoute gl_router_mg_string(const GLProfile *p, const char *key, char *buf, size_t len) {
    if (!p || !key || !buf || len == 0) return GL_ROUTE_PASS;
    char v[32];
    const char *s = NULL;
    if (!lookup(p, "ProductType", "HWModelStr", "ProductVersion", key, &s, v, sizeof v))
        return GL_ROUTE_PASS;
    size_t n = strlen(s);
    if (n >= len) return GL_ROUTE_PASS; /* cannot fit: let the original answer */
    memcpy(buf, s, n + 1);
    return GL_ROUTE_OK;
}

GLRoute gl_router_sysctl(const GLProfile *p, const char *name, void *oldp, size_t *oldlenp) {
    if (!p || !name || !oldlenp) return GL_ROUTE_PASS;
    char v[32];
    const char *s = NULL;
    if (!lookup(p, "hw.machine", "hw.model", "kern.osproductversion", name, &s, v, sizeof v))
        return GL_ROUTE_PASS;
    size_t need = strlen(s) + 1;
    if (oldp == NULL) { *oldlenp = need; return GL_ROUTE_OK; }
    if (*oldlenp < need) { *oldlenp = need; return GL_ROUTE_NOMEM; }
    memcpy(oldp, s, need);
    *oldlenp = need;
    return GL_ROUTE_OK;
}

int gl_router_os_at_least(const GLProfile *p, long maj, long min, long patch) {
    if (!p) return 0;
    if (p->os_major != maj) return p->os_major > maj;
    if (p->os_minor != min) return p->os_minor > min;
    return p->os_patch >= patch;
}

void gl_router_uname_machine(const GLProfile *p, char *machine256) {
    if (!p || !machine256) return;
    const char *z = memchr(p->machine, '\0', sizeof p->machine);
    size_t n = z ? (size_t)(z - p->machine) : sizeof p->machine; /* bounded by GL_MACHINE_LEN < 256 */
    memset(machine256, 0, 256);
    memcpy(machine256, p->machine, n);
}
