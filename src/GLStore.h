#ifndef GL_STORE_H
#define GL_STORE_H

#include <stddef.h>
#include "GLProfile.h"

/*
 * Pure C helpers for the Ghostlify-owned plist store (D-012). The plist maps
 * "<bundleId>|<containerId>" to a {machine, osVersion} pair. This file holds the shared
 * names and result codes and builds and validates keys; file I/O lives in GLStoreRoot.h.
 */
#define GL_STORE_SCHEMA_VERSION 1
#define GL_STORE_MAX_BYTES 65536
#define GL_STORE_ID_MAX 128
#define GL_STORE_KEY_MAX (GL_STORE_ID_MAX + 1 + GL_STORE_ID_MAX + 1) /* with NUL */

/* Extra top-level string key: the Home screen mode of the settings UI. */
#define GL_STORE_UIMODE_KEY "uiMode"
#define GL_STORE_UIMODE_LOCAL "local"
#define GL_STORE_UIMODE_GLOBAL "global"

/* Optional top-level dict {machine, osVersion}: the profile Global mode applies.
 * Written by `ghostlifyctl set/clear --global` and by Settings (gl_root_write_global). */
#define GL_STORE_GLOBAL_PROFILE_KEY "globalProfile"

typedef enum {
    GL_STORE_HIT = 0,    /* success; for a lookup, *out filled via gl_profile_make */
    GL_STORE_MISS,       /* file or entry absent (not an error) */
    GL_STORE_UNREADABLE, /* file exists but could not be read or written (permissions, sandbox, I/O) */
    GL_STORE_INVALID,    /* file/entry malformed, oversize, wrong version, or tuple rejected */
    GL_STORE_BAD_ARG     /* bundle/container id rejected by gl_store_id_valid, or bad mode value */
} GLStoreResult;

/* 1 if s is non-NULL, 1..GL_STORE_ID_MAX chars, all in [A-Za-z0-9._-]; else 0. */
int gl_store_id_valid(const char *s);

/*
 * Builds "<bundle_id>|<container_id>" into out. Both ids must satisfy
 * gl_store_id_valid. Returns GL_OK, GL_ERR_NULL (NULL pointer or outlen 0), or
 * GL_ERR_STRING (invalid id or outlen too small). On any failure out (when
 * non-NULL and outlen > 0) is zeroed over outlen bytes.
 */
GLStatus gl_store_key(const char *bundle_id, const char *container_id, char *out, size_t outlen);

#endif
