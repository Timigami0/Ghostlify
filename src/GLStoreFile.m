#import <Foundation/Foundation.h>
#import <libroot.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "GLSafeRead.h"
#include "GLStore.h"
#include "GLStoreFile.h"

#define GL_STORE_PLIST_REL @"/var/mobile/Library/Preferences/com.timigami.ghostlify.plist"

NSString *GLStorePlistPath(void) {
    return JBROOT_PATH_NSSTRING(GL_STORE_PLIST_REL);
}

/* Bounded read of a regular file (no symlink on the last component). */
static GLStoreResult read_file(NSString *path, NSData **out, int *err) {
    *out = nil;
    const char *p = path.fileSystemRepresentation;
    if (!p) return GL_STORE_UNREADABLE;
    int fd = -1;
    long size = 0;
    int oerr = 0;
    switch (gl_safe_open_regular(p, GL_STORE_MAX_BYTES, &fd, &size, &oerr)) {
        case GL_SAFE_OK: break;
        case GL_SAFE_MISS: if (err) *err = oerr; return GL_STORE_MISS;
        case GL_SAFE_INVALID: return GL_STORE_INVALID;
        case GL_SAFE_UNREADABLE:
        case GL_SAFE_BAD_ARG:
        default: if (err) *err = oerr; return GL_STORE_UNREADABLE;
    }
    size_t want = (size_t)size, got = 0;
    NSMutableData *buf = [NSMutableData dataWithLength:want];
    while (got < want) {
        ssize_t n = read(fd, (char *)buf.mutableBytes + got, want - got);
        if (n < 0) { if (errno == EINTR) continue; if (err) *err = errno; close(fd); return GL_STORE_UNREADABLE; }
        if (n == 0) break;
        got += (size_t)n;
    }
    close(fd);
    if (got != want) return GL_STORE_INVALID;
    *out = buf;
    return GL_STORE_HIT;
}

/* Parses and checks the top-level shape. Returns the entries dict on HIT. */
static GLStoreResult load_entries(NSString *path, NSDictionary **entries, int *err) {
    *entries = nil;
    NSData *data = nil;
    GLStoreResult r = read_file(path, &data, err);
    if (r != GL_STORE_HIT) return r;
    id root = [NSPropertyListSerialization propertyListWithData:data
                                                        options:NSPropertyListImmutable
                                                         format:NULL
                                                          error:NULL];
    if (![root isKindOfClass:NSDictionary.class]) return GL_STORE_INVALID;
    id ver = ((NSDictionary *)root)[@"version"];
    if (![ver isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)ver) != CFNumberGetTypeID() ||
        CFNumberIsFloatType((__bridge CFNumberRef)ver) ||
        [(NSNumber *)ver longLongValue] != GL_STORE_SCHEMA_VERSION) return GL_STORE_INVALID;
    id ents = ((NSDictionary *)root)[@"entries"];
    if (![ents isKindOfClass:NSDictionary.class]) return GL_STORE_INVALID;
    *entries = ents;
    return GL_STORE_HIT;
}

GLStoreResult GLStoreLookup(NSString *path, const char *bundleId, const char *containerId, GLProfile *out) {
    if (!out) return GL_STORE_BAD_ARG;
    memset(out, 0, sizeof *out);
    char key[GL_STORE_KEY_MAX];
    if (gl_store_key(bundleId, containerId, key, sizeof key) != GL_OK) return GL_STORE_BAD_ARG;
    @try {
        NSDictionary *entries = nil;
        GLStoreResult r = load_entries(path, &entries, NULL);
        if (r != GL_STORE_HIT) return r;
        id e = entries[[NSString stringWithUTF8String:key]];
        if (!e) return GL_STORE_MISS;
        if (![e isKindOfClass:NSDictionary.class]) return GL_STORE_INVALID;
        id machine = ((NSDictionary *)e)[@"machine"];
        id version = ((NSDictionary *)e)[@"osVersion"];
        if (![machine isKindOfClass:NSString.class] || ![version isKindOfClass:NSString.class]) return GL_STORE_INVALID;
        GLProfile p;
        if (gl_profile_make([(NSString *)machine UTF8String], [(NSString *)version UTF8String], &p) != GL_OK)
            return GL_STORE_INVALID;
        *out = p;
        return GL_STORE_HIT;
    } @catch (id e) {
        memset(out, 0, sizeof *out);
        return GL_STORE_INVALID;
    }
}

GLStoreResult GLStoreListKeys(NSString *path, NSArray<NSString *> **keys) {
    if (!keys) return GL_STORE_BAD_ARG;
    *keys = nil;
    @try {
        NSDictionary *entries = nil;
        GLStoreResult r = load_entries(path, &entries, NULL);
        if (r != GL_STORE_HIT) return r;
        NSMutableArray *out = [NSMutableArray array];
        for (id k in entries) {
            if (![k isKindOfClass:NSString.class]) return GL_STORE_INVALID;
            [out addObject:k];
        }
        *keys = [out sortedArrayUsingSelector:@selector(compare:)];
        return GL_STORE_HIT;
    } @catch (id e) {
        *keys = nil;
        return GL_STORE_INVALID;
    }
}

static GLStoreResult write_atomic(NSString *path, NSData *data, int *err) {
    if (data.length > GL_STORE_MAX_BYTES) return GL_STORE_INVALID;
    const char *p = path.fileSystemRepresentation;
    if (!p) return GL_STORE_UNREADABLE;
    NSString *dir = path.stringByDeletingLastPathComponent;
    NSString *tmpl = [dir stringByAppendingPathComponent:@".com.timigami.ghostlify.tmp.XXXXXX"];
    char *tmp = strdup(tmpl.fileSystemRepresentation);
    if (!tmp) return GL_STORE_UNREADABLE;
    int fd = mkstemp(tmp); /* fails if the directory does not exist: we never mkdir */
    if (fd < 0) { if (err) *err = errno; free(tmp); return GL_STORE_UNREADABLE; }
    const char *b = data.bytes;
    size_t left = data.length;
    GLStoreResult r = GL_STORE_HIT;
    while (left > 0) {
        ssize_t n = write(fd, b, left);
        if (n < 0) { if (errno == EINTR) continue; if (err) *err = errno; r = GL_STORE_UNREADABLE; break; }
        b += n; left -= (size_t)n;
    }
    if (r == GL_STORE_HIT && (fchmod(fd, 0644) != 0 || fsync(fd) != 0)) { if (err) *err = errno; r = GL_STORE_UNREADABLE; }
    close(fd);
    if (r == GL_STORE_HIT && rename(tmp, p) != 0) { if (err) *err = errno; r = GL_STORE_UNREADABLE; }
    if (r != GL_STORE_HIT) unlink(tmp);
    free(tmp);
    return r;
}

GLStoreResult GLStoreWrite(NSString *path, const char *bundleId, const char *containerId,
                           const char *machine, const char *osVersion, int *errnoOut) {
    char key[GL_STORE_KEY_MAX];
    if (gl_store_key(bundleId, containerId, key, sizeof key) != GL_OK) return GL_STORE_BAD_ARG;
    GLProfile probe;
    if (machine) {
        if (!osVersion || gl_profile_make(machine, osVersion, &probe) != GL_OK) return GL_STORE_INVALID;
    }
    @try {
        NSDictionary *entries = nil;
        GLStoreResult r = load_entries(path, &entries, errnoOut);
        if (r == GL_STORE_MISS) {
            if (!machine) return GL_STORE_MISS; /* nothing to clear */
            entries = @{};
        } else if (r != GL_STORE_HIT) {
            return r; /* never overwrite a file that is not valid v1 */
        }
        NSMutableDictionary *m = [entries mutableCopy];
        NSString *k = [NSString stringWithUTF8String:key];
        if (machine) {
            m[k] = @{ @"machine": [NSString stringWithUTF8String:machine],
                      @"osVersion": [NSString stringWithUTF8String:osVersion] };
        } else {
            if (!m[k]) return GL_STORE_MISS;
            [m removeObjectForKey:k];
        }
        NSDictionary *root = @{ @"version": @(GL_STORE_SCHEMA_VERSION), @"entries": m };
        NSData *data = [NSPropertyListSerialization dataWithPropertyList:root
                                                                  format:NSPropertyListXMLFormat_v1_0
                                                                 options:0
                                                                   error:NULL];
        if (!data) return GL_STORE_INVALID;
        return write_atomic(path, data, errnoOut);
    } @catch (id e) {
        return GL_STORE_INVALID;
    }
}
