#ifndef GL_TEST_CHECK_H
#define GL_TEST_CHECK_H
#include <stdio.h>
#include <string.h>
#include "GLProfile.h"

static int g_pass, g_fail;
#define CHECK(c) do { if (c) g_pass++; else { g_fail++; \
    printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static int zeroed(const GLProfile *p) {
    GLProfile z; memset(&z, 0, sizeof z);
    return memcmp(p, &z, sizeof z) == 0;
}
#define TEST_DONE() do { printf("%d checks, %d failed\n", g_pass + g_fail, g_fail); \
    return g_fail ? 1 : 0; } while (0)
#endif
