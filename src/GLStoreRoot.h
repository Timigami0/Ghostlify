#ifndef GL_STORE_ROOT_H
#define GL_STORE_ROOT_H

/*
 * PRIVATE header: load, check and atomically rewrite the root dictionary of the store
 * plist, and apply its UI mode to a resolved profile. Plain C on the CoreFoundation C API (no Objective-C, no Foundation).
 * Include it ONLY from src/GLStoreFile.m, src/GLCtlGlobal.h, src/GLSharedUI.h and
 * tests/test_store.c. The functions are
 * `static` in a header on purpose: the device and host makefiles stay unchanged, and the
 * host test compiles this same code against the stand-in in tests/CoreFoundation/.
 *
 * Every writer works on a mutable copy of the loaded root and changes only its own key,
 * so the other writers' keys and any unknown top-level keys survive. A file that exists but
 * is unreadable or not valid v1 is never rewritten. Writers are not locked against each
 * other.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "GLProvider.h" /* GLProviderResult */
#include "GLSafeRead.h"
#include "GLStore.h"

#define GL_ROOT_TMP_NAME ".com.timigami.ghostlify.tmp.XXXXXX"
#define GL_ROOT_OSVERSION_LEN 32 /* gl_parse_version accepts at most 31 chars */

/*
 * Bounded read of a regular file (no symlink on the last component), parse and v1 shape
 * check. On GL_STORE_HIT the caller owns *out (CFRelease); otherwise *out is NULL.
 * err (optional) is set only when there is an errno to report.
 */
static inline GLStoreResult gl_root_load(const char *path, CFDictionaryRef *out, int *err) {
    *out = NULL;
    if (!path) return GL_STORE_UNREADABLE;
    int fd = -1;
    long size = 0;
    int oerr = 0;
    switch (gl_safe_open_regular(path, GL_STORE_MAX_BYTES, &fd, &size, &oerr)) {
        case GL_SAFE_OK: break;
        case GL_SAFE_MISS: if (err) *err = oerr; return GL_STORE_MISS;
        case GL_SAFE_INVALID: return GL_STORE_INVALID;
        case GL_SAFE_UNREADABLE:
        case GL_SAFE_BAD_ARG:
        default: if (err) *err = oerr; return GL_STORE_UNREADABLE;
    }
    size_t want = (size_t)size, got = 0;
    unsigned char *buf = malloc(want ? want : 1);
    if (!buf) { close(fd); return GL_STORE_UNREADABLE; }
    while (got < want) {
        ssize_t n = read(fd, buf + got, want - got);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (err) *err = errno;
            free(buf);
            close(fd);
            return GL_STORE_UNREADABLE;
        }
        if (n == 0) break;
        got += (size_t)n;
    }
    close(fd);
    if (got != want) { free(buf); return GL_STORE_INVALID; }
    CFDataRef data = CFDataCreate(kCFAllocatorDefault, buf, (CFIndex)want);
    free(buf);
    if (!data) return GL_STORE_INVALID;
    CFPropertyListRef root = CFPropertyListCreateWithData(kCFAllocatorDefault, data,
                                                          kCFPropertyListImmutable, NULL, NULL);
    CFRelease(data);
    if (!root) return GL_STORE_INVALID;

    int ok = 0;
    if (CFGetTypeID(root) == CFDictionaryGetTypeID()) {
        CFTypeRef ver = CFDictionaryGetValue((CFDictionaryRef)root, CFSTR("version"));
        CFTypeRef ents = CFDictionaryGetValue((CFDictionaryRef)root, CFSTR("entries"));
        long long v = 0;
        ok = ver && CFGetTypeID(ver) == CFNumberGetTypeID() && !CFNumberIsFloatType((CFNumberRef)ver) &&
             CFNumberGetValue((CFNumberRef)ver, kCFNumberLongLongType, &v) && v == GL_STORE_SCHEMA_VERSION &&
             ents && CFGetTypeID(ents) == CFDictionaryGetTypeID();
    }
    if (!ok) { CFRelease(root); return GL_STORE_INVALID; }
    *out = (CFDictionaryRef)root;
    return GL_STORE_HIT;
}

/*
 * Atomic replace: temp file in the same directory, mode 0644, fsync, rename. The directory
 * must already exist (we never mkdir).
 */
static inline GLStoreResult gl_root_save(const char *path, CFDictionaryRef root, int *err) {
    CFDataRef data = CFPropertyListCreateData(kCFAllocatorDefault, root,
                                              kCFPropertyListXMLFormat_v1_0, 0, NULL);
    if (!data) return GL_STORE_INVALID;
    size_t left = (size_t)CFDataGetLength(data);
    if (left > GL_STORE_MAX_BYTES) { CFRelease(data); return GL_STORE_INVALID; }
    if (!path) { CFRelease(data); return GL_STORE_UNREADABLE; }

    const char *slash = strrchr(path, '/');
    size_t dirlen = slash ? (size_t)(slash - path) + 1 : 0; /* including the '/' */
    char *tmp = malloc(dirlen + sizeof GL_ROOT_TMP_NAME);
    if (!tmp) { CFRelease(data); return GL_STORE_UNREADABLE; }
    memcpy(tmp, path, dirlen);
    memcpy(tmp + dirlen, GL_ROOT_TMP_NAME, sizeof GL_ROOT_TMP_NAME);

    int fd = mkstemp(tmp);
    if (fd < 0) { if (err) *err = errno; free(tmp); CFRelease(data); return GL_STORE_UNREADABLE; }
    const unsigned char *b = CFDataGetBytePtr(data);
    GLStoreResult r = GL_STORE_HIT;
    while (left > 0) {
        ssize_t n = write(fd, b, left);
        if (n < 0) { if (errno == EINTR) continue; if (err) *err = errno; r = GL_STORE_UNREADABLE; break; }
        b += n; left -= (size_t)n;
    }
    if (r == GL_STORE_HIT && (fchmod(fd, 0644) != 0 || fsync(fd) != 0)) { if (err) *err = errno; r = GL_STORE_UNREADABLE; }
    if (close(fd) != 0 && r == GL_STORE_HIT) { if (err) *err = errno; r = GL_STORE_UNREADABLE; }
    if (r == GL_STORE_HIT && rename(tmp, path) != 0) { if (err) *err = errno; r = GL_STORE_UNREADABLE; }
    if (r != GL_STORE_HIT) unlink(tmp);
    free(tmp);
    CFRelease(data);
    return r;
}

/* A new v1 root: {version, entries: {}}. NULL on allocation failure. */
static inline CFMutableDictionaryRef gl_root_new(void) {
    int v = GL_STORE_SCHEMA_VERSION;
    CFNumberRef ver = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &v);
    CFMutableDictionaryRef ents = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CFMutableDictionaryRef root = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (ver && ents && root) {
        CFDictionarySetValue(root, CFSTR("version"), ver);
        CFDictionarySetValue(root, CFSTR("entries"), ents);
    } else if (root) {
        CFRelease(root);
        root = NULL;
    }
    if (ver) CFRelease(ver);
    if (ents) CFRelease(ents);
    return root;
}

/*
 * What every writer starts from: a mutable copy of the stored root, or a new root if the
 * file is missing and create is set. On GL_STORE_HIT the caller owns *out; otherwise *out is
 * NULL. A file that is not valid v1 is reported, never replaced.
 */
static inline GLStoreResult gl_root_load_mutable(const char *path, int create, CFMutableDictionaryRef *out,
                                                 int *err) {
    *out = NULL;
    CFDictionaryRef root = NULL;
    GLStoreResult r = gl_root_load(path, &root, err);
    if (r == GL_STORE_MISS) {
        if (!create) return GL_STORE_MISS;
    } else if (r != GL_STORE_HIT) {
        return r;
    }
    *out = root ? CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0, root) : gl_root_new();
    if (root) CFRelease(root);
    return *out ? GL_STORE_HIT : GL_STORE_INVALID;
}

/* The stored form of a profile: {machine, osVersion}. NULL on failure; the caller owns it. */
static inline CFMutableDictionaryRef gl_root_profile_dict(const char *machine, const char *osVersion) {
    CFStringRef m = CFStringCreateWithCString(kCFAllocatorDefault, machine, kCFStringEncodingUTF8);
    CFStringRef o = CFStringCreateWithCString(kCFAllocatorDefault, osVersion, kCFStringEncodingUTF8);
    CFMutableDictionaryRef d = CFDictionaryCreateMutable(kCFAllocatorDefault, 0,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (m && o && d) {
        CFDictionarySetValue(d, CFSTR("machine"), m);
        CFDictionarySetValue(d, CFSTR("osVersion"), o);
    } else if (d) {
        CFRelease(d);
        d = NULL;
    }
    if (m) CFRelease(m);
    if (o) CFRelease(o);
    return d;
}

/*
 * Inserts/replaces (machine != NULL) or removes (machine == NULL) one entry. Contract and
 * result codes are those of GLStoreWrite (src/GLStoreFile.h).
 */
static inline GLStoreResult gl_root_write_entry(const char *path, const char *bundleId, const char *containerId,
                                                const char *machine, const char *osVersion, int *err) {
    char key[GL_STORE_KEY_MAX];
    if (gl_store_key(bundleId, containerId, key, sizeof key) != GL_OK) return GL_STORE_BAD_ARG;
    GLProfile probe;
    if (machine) {
        if (!osVersion || gl_profile_make(machine, osVersion, &probe) != GL_OK) return GL_STORE_INVALID;
    }
    CFMutableDictionaryRef next = NULL;
    GLStoreResult r = gl_root_load_mutable(path, machine != NULL, &next, err); /* MISS: nothing to clear */
    if (r != GL_STORE_HIT) return r;

    CFMutableDictionaryRef ents = CFDictionaryCreateMutableCopy(kCFAllocatorDefault, 0,
        (CFDictionaryRef)CFDictionaryGetValue(next, CFSTR("entries")));
    CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
    r = (ents && k) ? GL_STORE_HIT : GL_STORE_INVALID;
    if (r == GL_STORE_HIT && machine) {
        CFMutableDictionaryRef e = gl_root_profile_dict(machine, osVersion);
        if (e) {
            CFDictionarySetValue(ents, k, e);
            CFRelease(e);
        } else {
            r = GL_STORE_INVALID;
        }
    } else if (r == GL_STORE_HIT) {
        if (CFDictionaryContainsKey(ents, k)) CFDictionaryRemoveValue(ents, k);
        else r = GL_STORE_MISS; /* absent entry: nothing is written */
    }
    if (r == GL_STORE_HIT) {
        CFDictionarySetValue(next, CFSTR("entries"), ents);
        r = gl_root_save(path, next, err);
    }
    if (k) CFRelease(k);
    if (ents) CFRelease(ents);
    CFRelease(next);
    return r;
}

/* 1 only if uiMode is exactly the global value. */
static inline int gl_root_is_global(CFDictionaryRef root) {
    CFTypeRef v = CFDictionaryGetValue(root, CFSTR(GL_STORE_UIMODE_KEY));
    return v && CFEqual(v, CFSTR(GL_STORE_UIMODE_GLOBAL));
}

/*
 * *isGlobal is 1 only if the file is valid v1 and uiMode is exactly the global value.
 * Returns the load result (HIT also when the key is absent).
 */
static inline GLStoreResult gl_root_read_mode(const char *path, int *isGlobal) {
    *isGlobal = 0;
    CFDictionaryRef root = NULL;
    GLStoreResult r = gl_root_load(path, &root, NULL);
    if (r != GL_STORE_HIT) return r;
    *isGlobal = gl_root_is_global(root);
    CFRelease(root);
    return GL_STORE_HIT;
}

/*
 * Stores mode, which must be exactly one of the two uiMode values (else GL_STORE_BAD_ARG).
 * Creates the file if missing; refuses to rewrite an unreadable or invalid one.
 */
static inline GLStoreResult gl_root_write_mode(const char *path, const char *mode, int *err) {
    if (!mode || (strcmp(mode, GL_STORE_UIMODE_LOCAL) != 0 && strcmp(mode, GL_STORE_UIMODE_GLOBAL) != 0))
        return GL_STORE_BAD_ARG;
    CFMutableDictionaryRef next = NULL;
    GLStoreResult r = gl_root_load_mutable(path, 1, &next, err);
    if (r != GL_STORE_HIT) return r;
    CFStringRef value = CFStringCreateWithCString(kCFAllocatorDefault, mode, kCFStringEncodingUTF8);
    r = GL_STORE_INVALID;
    if (value) {
        CFDictionarySetValue(next, CFSTR(GL_STORE_UIMODE_KEY), value);
        r = gl_root_save(path, next, err);
        CFRelease(value);
    }
    CFRelease(next);
    return r;
}

/* 1 only if d[key] is a string that fits buf (NUL included) as UTF-8. */
static inline int gl_root_string(CFDictionaryRef d, CFStringRef key, char *buf, CFIndex size) {
    CFTypeRef v = CFDictionaryGetValue(d, key);
    return v && CFGetTypeID(v) == CFStringGetTypeID() &&
           CFStringGetCString((CFStringRef)v, buf, size, kCFStringEncodingUTF8);
}

/* The stored shared profile. *out is written only on success (return 1). */
static inline int gl_root_shared_profile(CFTypeRef shared, GLProfile *out) {
    char machine[GL_MACHINE_LEN], os[GL_ROOT_OSVERSION_LEN];
    GLProfile p;
    if (CFGetTypeID(shared) != CFDictionaryGetTypeID() ||
        !gl_root_string((CFDictionaryRef)shared, CFSTR("machine"), machine, sizeof machine) ||
        !gl_root_string((CFDictionaryRef)shared, CFSTR("osVersion"), os, sizeof os) ||
        gl_profile_make(machine, os, &p) != GL_OK)
        return 0;
    *out = p;
    return 1;
}

/*
 * Sets/replaces (machine != NULL) or removes (machine == NULL) globalProfile, keeping every
 * other key. A tuple gl_profile_make rejects gives GL_STORE_INVALID before the file is read.
 * Removing from a missing file, or removing an absent key, returns GL_STORE_MISS and writes
 * nothing. A present key is replaced or removed whatever it holds.
 */
static inline GLStoreResult gl_root_write_global(const char *path, const char *machine, const char *osVersion,
                                                 int *err) {
    GLProfile probe;
    if (machine) {
        if (!osVersion || gl_profile_make(machine, osVersion, &probe) != GL_OK) return GL_STORE_INVALID;
    }
    CFMutableDictionaryRef next = NULL;
    GLStoreResult r = gl_root_load_mutable(path, machine != NULL, &next, err);
    if (r != GL_STORE_HIT) return r;
    if (machine) {
        CFMutableDictionaryRef d = gl_root_profile_dict(machine, osVersion);
        if (d) {
            CFDictionarySetValue(next, CFSTR(GL_STORE_GLOBAL_PROFILE_KEY), d);
            CFRelease(d);
        } else {
            r = GL_STORE_INVALID;
        }
    } else if (CFDictionaryContainsKey(next, CFSTR(GL_STORE_GLOBAL_PROFILE_KEY))) {
        CFDictionaryRemoveValue(next, CFSTR(GL_STORE_GLOBAL_PROFILE_KEY));
    } else {
        r = GL_STORE_MISS;
    }
    if (r == GL_STORE_HIT) r = gl_root_save(path, next, err);
    CFRelease(next);
    return r;
}

/*
 * Reads globalProfile. *out is zeroed unless GL_STORE_HIT. MISS: no file or no key.
 * INVALID: the file is not valid v1, or the stored value is malformed or rejected.
 */
static inline GLStoreResult gl_root_read_global(const char *path, GLProfile *out) {
    if (!out) return GL_STORE_BAD_ARG;
    memset(out, 0, sizeof *out);
    CFDictionaryRef root = NULL;
    GLStoreResult r = gl_root_load(path, &root, NULL);
    if (r != GL_STORE_HIT) return r;
    CFTypeRef shared = CFDictionaryGetValue(root, CFSTR(GL_STORE_GLOBAL_PROFILE_KEY));
    if (!shared) r = GL_STORE_MISS;
    else if (!gl_root_shared_profile(shared, out)) r = GL_STORE_INVALID;
    CFRelease(root);
    return r;
}

/*
 * Applies the UI mode to a container's own resolution. own: what the container resolved to by
 * itself; *p: that profile on entry, the profile to use on return, zeroed unless the result
 * is GL_PROVIDER_OK.
 * A container is "chosen" only if own is OK. Any other own result is returned unchanged and
 * the file is not read, so Global never reaches a container without its own profile (C3).
 * For a chosen container: Global plus a valid globalProfile gives the shared profile; Global
 * plus a malformed or rejected one gives ERROR; everything else (Local, missing or unknown
 * mode, no globalProfile, file missing, unreadable or not valid v1) keeps the own profile.
 */
static inline GLProviderResult gl_root_apply_mode(const char *path, GLProviderResult own, GLProfile *p) {
    if (!p) return GL_PROVIDER_ERROR;
    if (own != GL_PROVIDER_OK) {
        memset(p, 0, sizeof *p);
        return own;
    }
    CFDictionaryRef root = NULL;
    if (gl_root_load(path, &root, NULL) != GL_STORE_HIT) return own;
    CFTypeRef shared = gl_root_is_global(root)
        ? CFDictionaryGetValue(root, CFSTR(GL_STORE_GLOBAL_PROFILE_KEY)) : NULL;
    GLProviderResult r = own;
    if (shared && !gl_root_shared_profile(shared, p)) {
        memset(p, 0, sizeof *p);
        r = GL_PROVIDER_ERROR;
    }
    CFRelease(root);
    return r;
}

#endif
