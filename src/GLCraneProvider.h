#ifndef GL_CRANE_PROVIDER_H
#define GL_CRANE_PROVIDER_H

#include "GLProvider.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Provider backed by Crane (libCrane) through libSandy-granted XPC. Device
 * only; not host-testable. resolve() returns:
 *   GL_PROVIDER_ERROR  libSandy missing/failed, Crane threw, or stored values invalid
 *                      (Crane keys or Ghostlify plist entry/file malformed or unreadable)
 *   GL_PROVIDER_NONE   no active container, or container not configured for Ghostlify
 *                      (no Crane keys and no Ghostlify plist entry)
 *   GL_PROVIDER_OK     profile built via gl_profile_make
 * No CraneManager call happens before libSandy_applyProfile("Ghostlify") succeeds.
 * Lookup order for an active container: (a) Crane container-settings keys (ASSUMPTION,
 * D-009): "ghostlify.machine", "ghostlify.osVersion"; (b) Ghostlify-owned plist entry
 * "<bundleId>|<containerId>" (src/GLStoreFile.h, D-012). Crane keys, when both present, win.
 * The result of that lookup is the container's own profile. Only when it is OK, the plist UI
 * mode is applied (GLStoreApplyUIMode): Global with a globalProfile replaces it, or gives
 * ERROR if that profile is invalid; Local or an unreadable mode keeps it.
 */
GLProvider gl_crane_provider(void);

#ifdef __cplusplus
}
#endif

#endif
