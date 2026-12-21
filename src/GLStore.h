#ifndef GL_STORE_H
#define GL_STORE_H

#include <stddef.h>
#include "GLProfile.h"

/*
 * Pure C helpers for the Ghostlify-owned plist store (D-012). The plist maps
 * "<bundleId>|<containerId>" to a {machine, osVersion} pair. This file only
 * builds and validates keys; file I/O lives in GLStoreFile.m.
 */
#define GL_STORE_SCHEMA_VERSION 1
#define GL_STORE_MAX_BYTES 65536
#define GL_STORE_ID_MAX 128
#define GL_STORE_KEY_MAX (GL_STORE_ID_MAX + 1 + GL_STORE_ID_MAX + 1) /* with NUL */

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
