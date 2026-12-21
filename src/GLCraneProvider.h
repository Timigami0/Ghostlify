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
 *   GL_PROVIDER_NONE   no active container, or container not configured for Ghostlify
 *   GL_PROVIDER_OK     profile built via gl_profile_make
 * No CraneManager call happens before libSandy_applyProfile("Ghostlify") succeeds.
 * Settings keys (ASSUMPTION, see D-009): "ghostlify.machine", "ghostlify.osVersion".
 */
GLProvider gl_crane_provider(void);

#ifdef __cplusplus
}
#endif

#endif
