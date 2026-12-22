#ifndef GL_STORE_FILE_H
#define GL_STORE_FILE_H

#import <Foundation/Foundation.h>
#include "GLProfile.h"

/*
 * Ghostlify-owned plist store, shared by the tweak (reader) and ghostlifyctl
 * (reader + writer) so the schema lives in one place (D-012).
 * Schema: { version: 1, entries: { "<bundleId>|<containerId>": { machine, osVersion } } }
 * Every failure is fail-closed: no profile is produced.
 */
typedef enum {
    GL_STORE_HIT = 0,    /* valid entry found, *out filled via gl_profile_make */
    GL_STORE_MISS,       /* file or entry absent (not an error) */
    GL_STORE_UNREADABLE, /* file exists but could not be read (permissions, sandbox, I/O) */
    GL_STORE_INVALID,    /* file/entry malformed, oversize, wrong version, or tuple rejected */
    GL_STORE_BAD_ARG     /* bundle/container id rejected by gl_store_id_valid */
} GLStoreResult;

/* <jbroot>/var/mobile/Library/Preferences/com.timigami.ghostlify.plist (libroot, /var/jb on rootless). */
NSString *GLStorePlistPath(void);

/* Reads one entry. *out is zeroed unless GL_STORE_HIT. */
GLStoreResult GLStoreLookup(NSString *path, const char *bundleId, const char *containerId, GLProfile *out);

/* Reads all entry keys (sorted). Returns GL_STORE_HIT with *keys set (possibly empty), MISS if no file. */
GLStoreResult GLStoreListKeys(NSString *path, NSArray<NSString *> **keys);

/*
 * Inserts/replaces (machine != NULL) or removes (machine == NULL) one entry, atomically
 * (temp file in the same directory + rename, mode 0644). The directory must already
 * exist. Refuses (GL_STORE_INVALID) to rewrite a file that is not valid v1. Removing from
 * a missing file returns GL_STORE_MISS. Returns GL_STORE_HIT on success.
 * *errnoOut (optional) receives errno for GL_STORE_UNREADABLE.
 */
GLStoreResult GLStoreWrite(NSString *path, const char *bundleId, const char *containerId,
                           const char *machine, const char *osVersion, int *errnoOut);

#endif
