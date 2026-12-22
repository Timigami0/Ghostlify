#include "GLProvider.h"

static GLProviderResult fake_resolve(void *ctx, GLProfile *out) {
    GLFakeProvider *f = (GLFakeProvider *)ctx;
    f->calls++;
    if (out) *out = f->profile;
    return f->result;
}

GLProvider gl_fake_provider(GLFakeProvider *fake) {
    GLProvider p = { fake, fake_resolve };
    return p;
}
