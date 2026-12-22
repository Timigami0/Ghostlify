#import <Foundation/Foundation.h>
#import <libroot.h>
#include <string.h>
#include "GLStore.h"
#include "GLStoreFile.h"
#include "GLStoreRoot.h"

#define GL_STORE_PLIST_REL @"/var/mobile/Library/Preferences/com.timigami.ghostlify.plist"

NSString *GLStorePlistPath(void) {
    return JBROOT_PATH_NSSTRING(GL_STORE_PLIST_REL);
}

/* The entries dictionary of a valid v1 store; loading and checks are in GLStoreRoot.h. */
static GLStoreResult load_entries(NSString *path, NSDictionary **entries) {
    *entries = nil;
    CFDictionaryRef cfroot = NULL;
    GLStoreResult r = gl_root_load(path.fileSystemRepresentation, &cfroot, NULL);
    if (r != GL_STORE_HIT) return r;
    NSDictionary *root = CFBridgingRelease(cfroot);
    *entries = root[@"entries"];
    return GL_STORE_HIT;
}

GLStoreResult GLStoreLookup(NSString *path, const char *bundleId, const char *containerId, GLProfile *out) {
    if (!out) return GL_STORE_BAD_ARG;
    memset(out, 0, sizeof *out);
    char key[GL_STORE_KEY_MAX];
    if (gl_store_key(bundleId, containerId, key, sizeof key) != GL_OK) return GL_STORE_BAD_ARG;
    @try {
        NSDictionary *entries = nil;
        GLStoreResult r = load_entries(path, &entries);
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
        GLStoreResult r = load_entries(path, &entries);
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

GLStoreResult GLStoreWrite(NSString *path, const char *bundleId, const char *containerId,
                           const char *machine, const char *osVersion, int *errnoOut) {
    @try {
        return gl_root_write_entry(path.fileSystemRepresentation, bundleId, containerId,
                                   machine, osVersion, errnoOut);
    } @catch (id e) {
        return GL_STORE_INVALID;
    }
}

GLStoreResult GLStoreReadUIMode(NSString *path, int *isGlobal) {
    if (!isGlobal) return GL_STORE_BAD_ARG;
    *isGlobal = 0;
    @try {
        return gl_root_read_mode(path.fileSystemRepresentation, isGlobal);
    } @catch (id e) {
        return GL_STORE_INVALID;
    }
}

GLStoreResult GLStoreWriteUIMode(NSString *path, const char *mode, int *errnoOut) {
    @try {
        return gl_root_write_mode(path.fileSystemRepresentation, mode, errnoOut);
    } @catch (id e) {
        return GL_STORE_INVALID;
    }
}

GLProviderResult GLStoreApplyUIMode(NSString *path, GLProviderResult own, GLProfile *profile) {
    @try {
        return gl_root_apply_mode(path.fileSystemRepresentation, own, profile);
    } @catch (id e) {
        if (profile) memset(profile, 0, sizeof *profile);
        return GL_PROVIDER_ERROR;
    }
}
