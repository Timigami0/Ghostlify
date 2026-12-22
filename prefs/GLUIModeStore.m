#import "GLUIModeStore.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "GLSafeRead.h"
#include "GLStore.h"

NSString * const GLUIModeKey = @"uiMode";
NSString * const GLUIModeLocal = @"local";
NSString * const GLUIModeGlobal = @"global";

/* load_root and write_atomic are small copies of the static helpers in src/GLStoreFile.m. */
static GLUIModeResult load_root(NSString *path, NSDictionary **out) {
    *out = nil;
    const char *p = path.fileSystemRepresentation;
    if (!p) return GL_UIMODE_UNREADABLE;
    int fd = -1;
    long size = 0;
    switch (gl_safe_open_regular(p, GL_STORE_MAX_BYTES, &fd, &size, NULL)) {
        case GL_SAFE_OK: break;
        case GL_SAFE_MISS: return GL_UIMODE_MISSING;
        case GL_SAFE_INVALID: return GL_UIMODE_INVALID;
        case GL_SAFE_UNREADABLE:
        case GL_SAFE_BAD_ARG:
        default: return GL_UIMODE_UNREADABLE;
    }
    size_t want = (size_t)size, got = 0;
    NSMutableData *buf = [NSMutableData dataWithLength:want];
    while (got < want) {
        ssize_t n = read(fd, (char *)buf.mutableBytes + got, want - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            close(fd);
            return GL_UIMODE_UNREADABLE;
        }
        if (n == 0) break;
        got += (size_t)n;
    }
    close(fd);
    if (got != want) return GL_UIMODE_INVALID;

    id root = [NSPropertyListSerialization propertyListWithData:buf
                                                        options:NSPropertyListImmutable
                                                         format:NULL
                                                          error:NULL];
    if (![root isKindOfClass:NSDictionary.class]) return GL_UIMODE_INVALID;
    id ver = ((NSDictionary *)root)[@"version"];
    if (![ver isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)ver) != CFNumberGetTypeID() ||
        CFNumberIsFloatType((__bridge CFNumberRef)ver) ||
        [(NSNumber *)ver longLongValue] != GL_STORE_SCHEMA_VERSION) return GL_UIMODE_INVALID;
    if (![((NSDictionary *)root)[@"entries"] isKindOfClass:NSDictionary.class]) return GL_UIMODE_INVALID;
    *out = root;
    return GL_UIMODE_OK;
}

static GLUIModeResult write_atomic(NSString *path, NSData *data) {
    if (data.length > GL_STORE_MAX_BYTES) return GL_UIMODE_INVALID;
    const char *p = path.fileSystemRepresentation;
    if (!p) return GL_UIMODE_UNREADABLE;
    NSString *dir = path.stringByDeletingLastPathComponent;
    NSString *tmpl = [dir stringByAppendingPathComponent:@".com.timigami.ghostlify.tmp.XXXXXX"];
    char *tmp = strdup(tmpl.fileSystemRepresentation);
    if (!tmp) return GL_UIMODE_UNREADABLE;
    int fd = mkstemp(tmp); /* fails if the directory does not exist: we never mkdir */
    if (fd < 0) { free(tmp); return GL_UIMODE_UNREADABLE; }
    const char *b = data.bytes;
    size_t left = data.length;
    GLUIModeResult r = GL_UIMODE_OK;
    while (left > 0) {
        ssize_t n = write(fd, b, left);
        if (n < 0) { if (errno == EINTR) continue; r = GL_UIMODE_UNREADABLE; break; }
        b += n; left -= (size_t)n;
    }
    if (r == GL_UIMODE_OK && (fchmod(fd, 0644) != 0 || fsync(fd) != 0)) r = GL_UIMODE_UNREADABLE;
    if (close(fd) != 0) r = GL_UIMODE_UNREADABLE;
    if (r == GL_UIMODE_OK && rename(tmp, p) != 0) r = GL_UIMODE_UNREADABLE;
    if (r != GL_UIMODE_OK) unlink(tmp);
    free(tmp);
    return r;
}

GLUIModeResult GLUIModeRead(NSString *path, NSString **mode) {
    *mode = GLUIModeLocal;
    @try {
        NSDictionary *root = nil;
        GLUIModeResult r = load_root(path, &root);
        if (r != GL_UIMODE_OK) return r;
        if ([GLUIModeGlobal isEqual:root[GLUIModeKey]]) *mode = GLUIModeGlobal;
        return GL_UIMODE_OK;
    } @catch (id e) {
        return GL_UIMODE_INVALID;
    }
}

GLUIModeResult GLUIModeWrite(NSString *path, NSString *mode) {
    if (![GLUIModeLocal isEqual:mode] && ![GLUIModeGlobal isEqual:mode]) return GL_UIMODE_INVALID;
    @try {
        NSDictionary *root = nil;
        GLUIModeResult r = load_root(path, &root);
        if (r == GL_UIMODE_MISSING) {
            root = @{ @"version": @(GL_STORE_SCHEMA_VERSION), @"entries": @{} };
        } else if (r != GL_UIMODE_OK) {
            return r; /* never overwrite a file that is not valid v1 */
        }
        NSMutableDictionary *m = [root mutableCopy];
        m[GLUIModeKey] = mode;
        NSData *data = [NSPropertyListSerialization dataWithPropertyList:m
                                                                  format:NSPropertyListXMLFormat_v1_0
                                                                 options:0
                                                                   error:NULL];
        if (!data) return GL_UIMODE_INVALID;
        return write_atomic(path, data);
    } @catch (id e) {
        return GL_UIMODE_INVALID;
    }
}
