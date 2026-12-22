#ifndef GL_PROVIDER_H
#define GL_PROVIDER_H

#include "GLProfile.h"

typedef enum { GL_PROVIDER_NONE = 0, GL_PROVIDER_OK, GL_PROVIDER_ERROR } GLProviderResult;
typedef enum { GL_PASSTHROUGH = 0, GL_USE_PROFILE } GLPassthrough;

typedef struct GLProvider {
    void *ctx;
    GLProviderResult (*resolve)(void *ctx, GLProfile *out);
} GLProvider;

/* Fail closed: anything but a valid OK result zeroes *out and passes through. */
GLPassthrough gl_resolve_checked(const GLProvider *prov, GLProfile *out);

/* Fake provider for host tests. */
typedef struct GLFakeProvider {
    GLProviderResult result;
    GLProfile profile;
    int calls;
} GLFakeProvider;

GLProvider gl_fake_provider(GLFakeProvider *fake);

#endif
