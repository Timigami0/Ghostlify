#ifndef GL_STORE_FILE_H
#define GL_STORE_FILE_H

#import <Foundation/Foundation.h>
#include "GLProfile.h"
#include "GLProvider.h" /* GLProviderResult */
#include "GLStore.h" /* GLStoreResult */

/*
 * Ghostlify-owned plist store, shared by the tweak (reader) and ghostlifyctl
 * (reader + writer) so the schema lives in one place (D-012).
 * Schema: { version: 1, entries: { "<bundleId>|<containerId>": { machine, osVersion } } }
 * Optional top-level keys: uiMode, globalProfile { machine, osVersion }.
 * A failed lookup produces no profile.
 */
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
 * a missing file, or removing an absent entry, returns GL_STORE_MISS and writes nothing.
 * All other top-level keys (uiMode included) are kept. Returns GL_STORE_HIT on success.
 * *errnoOut (optional) receives errno for GL_STORE_UNREADABLE.
 */
GLStoreResult GLStoreWrite(NSString *path, const char *bundleId, const char *containerId,
                           const char *machine, const char *osVersion, int *errnoOut);

/* *isGlobal is 1 only if a valid file stores exactly the global value. HIT if the file is valid v1. */
GLStoreResult GLStoreReadUIMode(NSString *path, int *isGlobal);

/*
 * Stores GL_STORE_UIMODE_LOCAL or GL_STORE_UIMODE_GLOBAL (else GL_STORE_BAD_ARG), keeping
 * every other key. Same file rules as GLStoreWrite; creates a missing file.
 */
GLStoreResult GLStoreWriteUIMode(NSString *path, const char *mode, int *errnoOut);

/*
 * Applies the UI mode to a container's own resolution (contract: gl_root_apply_mode in
 * src/GLStoreRoot.h). *profile is zeroed unless the result is GL_PROVIDER_OK.
 */
GLProviderResult GLStoreApplyUIMode(NSString *path, GLProviderResult own, GLProfile *profile);

#endif
