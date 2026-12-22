#ifndef GL_PROCESS_H
#define GL_PROCESS_H

#define GL_BUNDLE_ID_MAX 255

/*
 * Phase 1 injection gate (fail closed). Returns 1 only for a third-party
 * application process: bundle_path must end in ".app" (so app extensions
 * ".appex", daemons and other non-app processes are rejected) and the bundle
 * id must be non-empty, at most GL_BUNDLE_ID_MAX bytes, not SpringBoard and
 * not under "com.apple." (system apps are skipped in Phase 1).
 * NULL or malformed input returns 0.
 */
int gl_should_inject(const char *bundle_id, const char *bundle_path);

#endif
