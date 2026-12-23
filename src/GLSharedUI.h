#ifndef GL_SHARED_UI_H
#define GL_SHARED_UI_H

/*
 * PRIVATE header: every decision of the "Shared profile" section in Settings. Plain C, so
 * tests/test_store.c runs the same code the controller does. It lives in src/ so the existing
 * Makefile.host header wildcard tracks it. Include it ONLY from
 * prefs/GLPRootListController.m and tests/test_store.c.
 *
 * gl_profile_make is the only authority on whether a device and version are valid; the
 * reason given to the user is derived after it rejects. Input text comes with its UTF-8 byte
 * length, and text that does not fit whole is rejected, never cut.
 */
#include <stdio.h>
#include <string.h>
#include "GLStoreRoot.h"

#define GL_SHARED_TEXT_LEN 256

typedef enum {
    GL_SHARED_OK = 0,
    GL_SHARED_NO_DEVICE,  /* no device chosen, or not in the table */
    GL_SHARED_BAD_FORMAT, /* the version text is not a version */
    GL_SHARED_BAD_RANGE,  /* a version this device cannot have */
    GL_SHARED_FILE_ERROR  /* the store file cannot be read or written, or is not valid v1 */
} GLSharedResult;

/* The majors a device may be given: its table row within GL_SPOOF_OS_MIN..MAX. 0 if none. */
static inline int gl_shared_os_range(const char *machine, int *lo, int *hi) {
    *lo = *hi = 0;
    const GLDevice *d = gl_device_for_machine(machine);
    if (!d) return 0;
    int min = d->min_ios_major > GL_SPOOF_OS_MIN ? d->min_ios_major : GL_SPOOF_OS_MIN;
    int max = d->max_ios_major < GL_SPOOF_OS_MAX ? d->max_ios_major : GL_SPOOF_OS_MAX;
    if (min > max) return 0;
    *lo = min;
    *hi = max;
    return 1;
}

/* s if all len bytes of it are a C string shorter than size, else NULL. */
static inline const char *gl_shared_text(const char *s, size_t len, size_t size) {
    return s && len < size && strlen(s) == len ? s : NULL;
}

/* GL_SHARED_OK exactly when gl_profile_make accepts the whole texts. */
static inline GLSharedResult gl_shared_check(const char *machine, size_t machine_len,
                                             const char *version, size_t version_len) {
    const char *m = gl_shared_text(machine, machine_len, GL_MACHINE_LEN);
    const char *v = gl_shared_text(version, version_len, GL_ROOT_OSVERSION_LEN);
    GLProfile p;
    if (gl_profile_make(m, v, &p) == GL_OK) return GL_SHARED_OK;
    if (!gl_device_for_machine(m)) return GL_SHARED_NO_DEVICE;
    int maj, min, patch;
    if (gl_parse_version(v, &maj, &min, &patch) != GL_OK) return GL_SHARED_BAD_FORMAT;
    return GL_SHARED_BAD_RANGE;
}

/* The alert text for a rejected input. machine is only read for GL_SHARED_BAD_RANGE. */
static inline void gl_shared_reason_text(GLSharedResult r, const char *machine, char *out, size_t size) {
    int lo, hi;
    switch (r) {
        case GL_SHARED_NO_DEVICE:
            snprintf(out, size, "Choose a device.");
            return;
        case GL_SHARED_BAD_FORMAT:
            snprintf(out, size, "Enter the iOS version as numbers, like 17.2.1.");
            return;
        case GL_SHARED_BAD_RANGE:
            if (!gl_shared_os_range(machine, &lo, &hi)) break;
            if (lo == hi)
                snprintf(out, size, "That version is not available for %s. Allowed: iOS %d.",
                         gl_device_for_machine(machine)->marketing, lo);
            else
                snprintf(out, size, "That version is not available for %s. Allowed: iOS %d to %d.",
                         gl_device_for_machine(machine)->marketing, lo, hi);
            return;
        case GL_SHARED_FILE_ERROR:
            snprintf(out, size, "The Ghostlify settings file could not be read or written.");
            return;
        case GL_SHARED_OK:
        default: break;
    }
    snprintf(out, size, "That profile is not valid.");
}

/* "17.2.1", or "16.5" when the patch is 0. */
static inline void gl_shared_version_text(const GLProfile *p, char *out, size_t size) {
    if (p->os_patch) snprintf(out, size, "%d.%d.%d", p->os_major, p->os_minor, p->os_patch);
    else snprintf(out, size, "%d.%d", p->os_major, p->os_minor);
}

/* The read-only row: the stored profile. Nothing from the file is shown unless it is valid. */
static inline void gl_shared_stored_text(const char *path, char *out, size_t size) {
    GLProfile p;
    char v[GL_ROOT_OSVERSION_LEN];
    switch (gl_root_read_global(path, &p)) {
        case GL_STORE_HIT:
            gl_shared_version_text(&p, v, sizeof v);
            snprintf(out, size, "%s, iOS %s", p.marketing, v);
            return;
        case GL_STORE_MISS: snprintf(out, size, "None"); return;
        case GL_STORE_INVALID: snprintf(out, size, "Invalid"); return;
        default: snprintf(out, size, "Cannot read"); return;
    }
}

/* The starting draft: the stored profile if valid, else both texts empty. */
static inline void gl_shared_draft(const char *path, char machine[GL_MACHINE_LEN],
                                   char version[GL_ROOT_OSVERSION_LEN]) {
    GLProfile p;
    machine[0] = version[0] = '\0';
    if (gl_root_read_global(path, &p) != GL_STORE_HIT) return;
    snprintf(machine, GL_MACHINE_LEN, "%s", p.machine);
    gl_shared_version_text(&p, version, GL_ROOT_OSVERSION_LEN);
}

/* Save: validates, then writes. Anything but GL_SHARED_OK leaves the file as it was. */
static inline GLSharedResult gl_shared_save(const char *path, const char *machine, size_t machine_len,
                                            const char *version, size_t version_len) {
    GLSharedResult r = gl_shared_check(machine, machine_len, version, version_len);
    if (r != GL_SHARED_OK) return r;
    return gl_root_write_global(path, machine, version, NULL) == GL_STORE_HIT ? GL_SHARED_OK
                                                                              : GL_SHARED_FILE_ERROR;
}

/* The alert after a successful save: what is now stored, and when it applies. */
static inline void gl_shared_saved_text(const char *path, char *out, size_t size) {
    char stored[GL_SHARED_TEXT_LEN];
    int global = 0;
    gl_shared_stored_text(path, stored, sizeof stored);
    gl_root_read_mode(path, &global);
    snprintf(out, size, "%s. %s", stored,
             global ? "A change applies the next time an app opens."
                    : "Mode is Local: this applies only when Mode is Global.");
}

/* Remove: clears the key whatever it holds. No file or no key is not an error. */
static inline GLSharedResult gl_shared_remove(const char *path) {
    GLStoreResult r = gl_root_write_global(path, NULL, NULL, NULL);
    return r == GL_STORE_HIT || r == GL_STORE_MISS ? GL_SHARED_OK : GL_SHARED_FILE_ERROR;
}

#endif
