#ifndef GL_UIMODE_STORE_H
#define GL_UIMODE_STORE_H

#import <Foundation/Foundation.h>

/*
 * The Home screen mode: one extra top-level string key "uiMode" next to "version" and
 * "entries" in the Ghostlify plist. The tweak reads it when it resolves a profile
 * (gl_root_apply_mode in src/GLStoreRoot.h). Schema stays version 1 because the entry reader
 * ignores unknown top-level keys.
 */
extern NSString * const GLUIModeKey;    /* @"uiMode" */
extern NSString * const GLUIModeLocal;  /* @"local" */
extern NSString * const GLUIModeGlobal; /* @"global" */

typedef enum {
    GL_UIMODE_OK = 0,     /* file is valid v1 (the key itself may be absent) */
    GL_UIMODE_MISSING,    /* no file */
    GL_UIMODE_UNREADABLE, /* open/read/write failure */
    GL_UIMODE_INVALID,    /* not valid v1, oversize, or rejected value */
} GLUIModeResult;

/* *mode is always set: GLUIModeGlobal only if stored exactly so, else GLUIModeLocal. */
GLUIModeResult GLUIModeRead(NSString *path, NSString **mode);

/*
 * Stores mode, preserving every other key. Accepts only the two constants' values.
 * Creates the file if missing (never the directory); refuses to rewrite an unreadable or
 * invalid file. Returns GL_UIMODE_OK only once the new file is in place.
 */
GLUIModeResult GLUIModeWrite(NSString *path, NSString *mode);

#endif
