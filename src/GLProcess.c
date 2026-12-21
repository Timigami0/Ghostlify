#include "GLProcess.h"
#include <string.h>

#define APP_SUFFIX ".app"
#define SPRINGBOARD_ID "com.apple.springboard"
#define APPLE_PREFIX "com.apple."

static int ends_with_app(const char *path) {
    size_t n = strlen(path), s = sizeof(APP_SUFFIX) - 1;
    if (n <= s) return 0; /* bare ".app" has no bundle name */
    return memcmp(path + n - s, APP_SUFFIX, s) == 0;
}

int gl_should_inject(const char *bundle_id, const char *bundle_path) {
    if (!bundle_id || !bundle_path) return 0;
    if (bundle_id[0] == '\0') return 0;
    if (memchr(bundle_id, '\0', GL_BUNDLE_ID_MAX + 1) == NULL) return 0; /* too long */
    if (!ends_with_app(bundle_path)) return 0;
    if (strcmp(bundle_id, SPRINGBOARD_ID) == 0) return 0;
    if (strncmp(bundle_id, APPLE_PREFIX, sizeof(APPLE_PREFIX) - 1) == 0) return 0;
    return 1;
}
