#import <Foundation/Foundation.h>
#import <os/log.h>
#import <libSandy.h>
#import <libCrane.h> /* local-only header under $THEOS/include, never in git (D-003) */
#include <string.h>
#include "GLCraneProvider.h"
#include "GLStoreFile.h"

#define GL_SANDY_PROFILE "Ghostlify"
#define GL_KEY_MACHINE @"ghostlify.machine"
#define GL_KEY_OSVERSION @"ghostlify.osVersion"

/* Fixed event codes only: no bundle ids, container ids or profile values in logs. */
static GLProviderResult fail(const char *event) {
    os_log(OS_LOG_DEFAULT, "ghostlify event=%{public}s", event);
    return GL_PROVIDER_ERROR;
}

/* The container's own profile (Crane keys, else plist entry), before the UI mode. */
static GLProviderResult own_profile(CraneManager *crane, NSString *appID, NSString *container, GLProfile *out) {
    /* (a) Crane container-settings keys (D-009 assumption), (b) Ghostlify plist (D-012). */
    NSDictionary *settings = [crane containerSettingsForContainerWithIdentifier:container
                                                     ofApplicationWithIdentifier:appID];
    if ([settings isKindOfClass:NSDictionary.class]) {
        id machine = settings[GL_KEY_MACHINE];
        id version = settings[GL_KEY_OSVERSION];
        if ([machine isKindOfClass:NSString.class] && [version isKindOfClass:NSString.class]) {
            GLProfile p;
            if (gl_profile_make([(NSString *)machine UTF8String], [(NSString *)version UTF8String], &p) != GL_OK)
                return fail("profile_invalid");
            *out = p;
            return GL_PROVIDER_OK;
        }
    }

    GLProfile sp;
    switch (GLStoreLookup(GLStorePlistPath(), appID.UTF8String, container.UTF8String, &sp)) {
        case GL_STORE_HIT:
            *out = sp;
            return GL_PROVIDER_OK;
        case GL_STORE_MISS:
        case GL_STORE_BAD_ARG: /* ids outside [A-Za-z0-9._-]{1,128} cannot be stored: not configured */
            return GL_PROVIDER_NONE;
        case GL_STORE_UNREADABLE:
            return fail("store_unreadable");
        case GL_STORE_INVALID:
        default:
            return fail("store_invalid");
    }
}

static GLProviderResult crane_resolve(void *ctx, GLProfile *out) {
    (void)ctx;
    if (!out) return GL_PROVIDER_ERROR;
    @try {
        /* libSandy first: the Crane XPC mach lookup is only allowed after this. */
        if (!libSandy_works()) return fail("sandy_unavailable");
        if (libSandy_applyProfile(GL_SANDY_PROFILE) != kLibSandySuccess) return fail("sandy_apply_failed");

        NSString *appID = NSBundle.mainBundle.bundleIdentifier;
        if (![appID isKindOfClass:NSString.class] || appID.length == 0) return fail("no_bundle_id");

        CraneManager *crane = [CraneManager sharedManager];
        if (!crane) return fail("crane_unavailable");

        NSString *container = [crane activeContainerIdentifierForApplicationWithIdentifier:appID];
        if (![container isKindOfClass:NSString.class] || container.length == 0) return GL_PROVIDER_NONE;

        GLProfile p;
        memset(&p, 0, sizeof p);
        GLProviderResult own = own_profile(crane, appID, container, &p);
        /* Global mode only ever replaces a profile the container already has (C3). */
        GLProviderResult result = GLStoreApplyUIMode(GLStorePlistPath(), own, &p);
        if (own == GL_PROVIDER_OK && result == GL_PROVIDER_ERROR) return fail("shared_invalid");
        if (result == GL_PROVIDER_OK) *out = p;
        return result;
    } @catch (id e) {
        return fail("crane_exception");
    }
}

GLProvider gl_crane_provider(void) {
    GLProvider p = { NULL, crane_resolve };
    return p;
}
