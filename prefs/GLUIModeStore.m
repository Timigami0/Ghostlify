#import "GLUIModeStore.h"
#include "GLStore.h"
#include "GLStoreFile.h"

NSString * const GLUIModeKey = @GL_STORE_UIMODE_KEY;
NSString * const GLUIModeLocal = @GL_STORE_UIMODE_LOCAL;
NSString * const GLUIModeGlobal = @GL_STORE_UIMODE_GLOBAL;

/* Thin mapping onto src/GLStoreFile.h; loading, checks and atomic writing live there. */
static GLUIModeResult map_result(GLStoreResult r) {
    switch (r) {
        case GL_STORE_HIT: return GL_UIMODE_OK;
        case GL_STORE_MISS: return GL_UIMODE_MISSING;
        case GL_STORE_UNREADABLE: return GL_UIMODE_UNREADABLE;
        case GL_STORE_INVALID:
        case GL_STORE_BAD_ARG:
        default: return GL_UIMODE_INVALID;
    }
}

GLUIModeResult GLUIModeRead(NSString *path, NSString **mode) {
    int global = 0;
    GLStoreResult r = GLStoreReadUIMode(path, &global);
    *mode = global ? GLUIModeGlobal : GLUIModeLocal;
    return map_result(r);
}

GLUIModeResult GLUIModeWrite(NSString *path, NSString *mode) {
    const char *value = NULL;
    if ([GLUIModeLocal isEqual:mode]) value = GL_STORE_UIMODE_LOCAL;
    else if ([GLUIModeGlobal isEqual:mode]) value = GL_STORE_UIMODE_GLOBAL;
    return map_result(GLStoreWriteUIMode(path, value, NULL)); /* NULL value is refused */
}
