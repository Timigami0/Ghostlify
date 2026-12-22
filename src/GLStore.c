#include <string.h>
#include "GLStore.h"

int gl_store_id_valid(const char *s) {
    if (!s) return 0;
    size_t n = 0;
    for (; s[n] != '\0'; n++) {
        if (n >= GL_STORE_ID_MAX) return 0;
        unsigned char c = (unsigned char)s[n];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-';
        if (!ok) return 0;
    }
    return n > 0;
}

GLStatus gl_store_key(const char *bundle_id, const char *container_id, char *out, size_t outlen) {
    if (!out || outlen == 0) return GL_ERR_NULL;
    GLStatus st = GL_OK;
    if (!bundle_id || !container_id) {
        st = GL_ERR_NULL;
    } else if (!gl_store_id_valid(bundle_id) || !gl_store_id_valid(container_id)) {
        st = GL_ERR_STRING;
    } else {
        size_t b = strlen(bundle_id), c = strlen(container_id);
        if (outlen < b + 1 + c + 1) {
            st = GL_ERR_STRING;
        } else {
            memcpy(out, bundle_id, b);
            out[b] = '|';
            memcpy(out + b + 1, container_id, c);
            out[b + 1 + c] = '\0';
            return GL_OK;
        }
    }
    memset(out, 0, outlen);
    return st;
}
