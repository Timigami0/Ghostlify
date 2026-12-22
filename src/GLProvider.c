#include "GLProvider.h"
#include <string.h>

GLPassthrough gl_resolve_checked(const GLProvider *prov, GLProfile *out) {
    if (!out) return GL_PASSTHROUGH;
    memset(out, 0, sizeof *out);
    if (!prov || !prov->resolve) return GL_PASSTHROUGH;
    GLProfile tmp;
    memset(&tmp, 0, sizeof tmp);
    if (prov->resolve(prov->ctx, &tmp) != GL_PROVIDER_OK) return GL_PASSTHROUGH;
    if (gl_profile_validate(&tmp) != GL_OK) return GL_PASSTHROUGH;
    *out = tmp;
    return GL_USE_PROFILE;
}
