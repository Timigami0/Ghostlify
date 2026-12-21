/*
 * NOTE: the device table below comes from model knowledge and is NOT
 * verified against Apple documentation or a real device.
 */
#include "GLProfile.h"
#include <string.h>

const GLDevice gl_devices[] = {
    {"iPhone X",            "iPhone10,3", "D22AP",   11, 16},
    {"iPhone XS",           "iPhone11,2", "D321AP",  12, 18},
    {"iPhone XS Max",       "iPhone11,6", "D331pAP", 12, 18},
    {"iPhone XR",           "iPhone11,8", "N841AP",  12, 18},
    {"iPhone 11",           "iPhone12,1", "N104AP",  13, 18},
    {"iPhone 11 Pro",       "iPhone12,3", "D421AP",  13, 18},
    {"iPhone 11 Pro Max",   "iPhone12,5", "D431AP",  13, 18},
    {"iPhone 12 mini",      "iPhone13,1", "D52gAP",  14, 18},
    {"iPhone 12",           "iPhone13,2", "D53gAP",  14, 18},
    {"iPhone 12 Pro",       "iPhone13,3", "D53pAP",  14, 18},
    {"iPhone 12 Pro Max",   "iPhone13,4", "D54pAP",  14, 18},
    {"iPhone 13 mini",      "iPhone14,4", "D16AP",   15, 18},
    {"iPhone 13",           "iPhone14,5", "D17AP",   15, 18},
    {"iPhone 13 Pro",       "iPhone14,2", "D63AP",   15, 18},
    {"iPhone 13 Pro Max",   "iPhone14,3", "D64AP",   15, 18},
    {"iPhone 14",           "iPhone14,7", "D27AP",   16, 18},
    {"iPhone 14 Plus",      "iPhone14,8", "D28AP",   16, 18},
    {"iPhone 14 Pro",       "iPhone15,2", "D73AP",   16, 18},
    {"iPhone 14 Pro Max",   "iPhone15,3", "D74AP",   16, 18},
    {"iPhone 15",           "iPhone15,4", "D37AP",   17, 18},
    {"iPhone 15 Plus",      "iPhone15,5", "D38AP",   17, 18},
    {"iPhone 15 Pro",       "iPhone16,1", "D83AP",   17, 18},
    {"iPhone 15 Pro Max",   "iPhone16,2", "D84AP",   17, 18},
};
const int gl_device_count = (int)(sizeof gl_devices / sizeof gl_devices[0]);

const char *gl_status_name(GLStatus s) {
    switch (s) {
    case GL_OK: return "GL_OK";
    case GL_ERR_NULL: return "GL_ERR_NULL";
    case GL_ERR_UNKNOWN_DEVICE: return "GL_ERR_UNKNOWN_DEVICE";
    case GL_ERR_MISMATCH: return "GL_ERR_MISMATCH";
    case GL_ERR_OS_RANGE: return "GL_ERR_OS_RANGE";
    case GL_ERR_PARSE: return "GL_ERR_PARSE";
    case GL_ERR_STRING: return "GL_ERR_STRING";
    }
    return "GL_ERR_INVALID_STATUS";
}

const GLDevice *gl_device_for_machine(const char *machine) {
    if (!machine) return NULL;
    for (int i = 0; i < gl_device_count; i++)
        if (strcmp(gl_devices[i].machine, machine) == 0) return &gl_devices[i];
    return NULL;
}

int gl_darwin_major_for_ios(int ios_major) {
    switch (ios_major) {
    case 15: return 21;
    case 16: return 22;
    case 17: return 23;
    case 18: return 24;
    default: return -1;
    }
}

/* Parses one decimal component; returns pointer past it or NULL. */
static const char *parse_component(const char *s, int *out) {
    int v = 0, digits = 0;
    while (*s >= '0' && *s <= '9') {
        int d = *s - '0';
        if (v > (GL_VERSION_COMPONENT_MAX - d) / 10) return NULL; /* overflow/range */
        v = v * 10 + d;
        digits++;
        s++;
    }
    if (digits == 0) return NULL;
    *out = v;
    return s;
}

GLStatus gl_parse_version(const char *s, int *maj, int *min, int *patch) {
    if (!s || !maj || !min || !patch) return GL_ERR_NULL;
    if (memchr(s, '\0', 32) == NULL) return GL_ERR_PARSE; /* > 31 chars */
    int v[3] = {0, 0, 0};
    int n = 0;
    const char *p = s;
    for (;;) {
        p = parse_component(p, &v[n]);
        if (!p) return GL_ERR_PARSE;
        n++;
        if (*p == '\0') break;
        if (*p != '.' || n == 3) return GL_ERR_PARSE;
        p++;
    }
    *maj = v[0]; *min = v[1]; *patch = v[2];
    return GL_OK;
}

static int in_range(const GLDevice *row, int major) {
    return major >= GL_SPOOF_OS_MIN && major <= GL_SPOOF_OS_MAX &&
           major >= row->min_ios_major && major <= row->max_ios_major;
}

GLStatus gl_profile_make(const char *machine, const char *os_version, GLProfile *out) {
    if (!out) return GL_ERR_NULL;
    memset(out, 0, sizeof *out);
    if (!machine || !os_version) return GL_ERR_NULL;
    const GLDevice *row = gl_device_for_machine(machine);
    if (!row) return GL_ERR_UNKNOWN_DEVICE;
    GLProfile tmp;
    memset(&tmp, 0, sizeof tmp);
    GLStatus st = gl_parse_version(os_version, &tmp.os_major, &tmp.os_minor, &tmp.os_patch);
    if (st != GL_OK) return st;
    if (!in_range(row, tmp.os_major)) return GL_ERR_OS_RANGE;
    strcpy(tmp.marketing, row->marketing);
    strcpy(tmp.machine, row->machine);
    strcpy(tmp.model, row->model);
    st = gl_profile_validate(&tmp);
    if (st != GL_OK) return st;
    *out = tmp;
    return GL_OK;
}

GLStatus gl_profile_validate(const GLProfile *p) {
    if (!p) return GL_ERR_NULL;
    if (!memchr(p->marketing, '\0', sizeof p->marketing) ||
        !memchr(p->machine, '\0', sizeof p->machine) ||
        !memchr(p->model, '\0', sizeof p->model))
        return GL_ERR_STRING;
    const GLDevice *row = gl_device_for_machine(p->machine);
    if (!row) return GL_ERR_UNKNOWN_DEVICE;
    if (strcmp(p->marketing, row->marketing) != 0) return GL_ERR_MISMATCH;
    if (strcmp(p->model, row->model) != 0) return GL_ERR_MISMATCH;
    if (!in_range(row, p->os_major)) return GL_ERR_OS_RANGE;
    if (p->os_minor < 0 || p->os_minor > GL_VERSION_COMPONENT_MAX ||
        p->os_patch < 0 || p->os_patch > GL_VERSION_COMPONENT_MAX)
        return GL_ERR_OS_RANGE;
    return GL_OK;
}
