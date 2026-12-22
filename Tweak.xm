#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <os/log.h>
#import <CoreFoundation/CoreFoundation.h>
#import <dispatch/dispatch.h>
#import <dlfcn.h>
#import <errno.h>
#import <stdlib.h>
#import <sys/sysctl.h>
#import <sys/utsname.h>
#import <CydiaSubstrate.h>

extern "C" {
#include "GLProfile.h"
#include "GLProvider.h"
#include "GLProcess.h"
#include "GLRouter.h"
}
#include "GLCraneProvider.h"

#define GL_RESOLVE_TIMEOUT_MS 500

/* Written exactly once, before any hook is installed, never again. Hooks only read it. */
static GLProfile gProfile;

/* ---- resolve once, bounded wait ---------------------------------------- */

enum { GL_CTX_PENDING = 0, GL_CTX_DONE = 1, GL_CTX_ABANDONED = 2 };

/* Heap context owned by whichever side finishes second. The worker never
 * touches globals, so a late result cannot change process state. */
typedef struct GLResolveCtx {
    int state;
    GLPassthrough result;
    GLProfile profile;
} GLResolveCtx;

static bool gl_resolve_bounded(GLProfile *out) {
    GLResolveCtx *ctx = (GLResolveCtx *)calloc(1, sizeof *ctx);
    if (!ctx) return false;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    if (!sem) { free(ctx); return false; }

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        GLProfile local;
        GLProvider prov = gl_crane_provider();
        GLPassthrough r = gl_resolve_checked(&prov, &local);
        ctx->profile = local;
        ctx->result = r;
        int prev = __atomic_exchange_n(&ctx->state, GL_CTX_DONE, __ATOMIC_ACQ_REL);
        if (prev == GL_CTX_ABANDONED) { free(ctx); return; } /* main gave up: we own it */
        dispatch_semaphore_signal(sem);
    });

    long timed_out = dispatch_semaphore_wait(
        sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)GL_RESOLVE_TIMEOUT_MS * NSEC_PER_MSEC));
    if (timed_out) {
        int prev = __atomic_exchange_n(&ctx->state, GL_CTX_ABANDONED, __ATOMIC_ACQ_REL);
        if (prev == GL_CTX_DONE) free(ctx); /* finished in the race window: still passthrough */
        return false;                       /* timeout is final for this process */
    }
    bool use = (ctx->result == GL_USE_PROFILE);
    if (use) *out = ctx->profile;
    free(ctx);
    return use;
}

/* ---- C function hooks --------------------------------------------------- */

static int (*orig_uname)(struct utsname *);
static int hook_uname(struct utsname *u) {
    int r = orig_uname(u);
    if (r == 0 && u) gl_router_uname_machine(&gProfile, u->machine);
    return r;
}

static int (*orig_sysctlbyname)(const char *, void *, size_t *, void *, size_t);
static int hook_sysctlbyname(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen) {
    if (newp == NULL && newlen == 0) { /* reads only */
        GLRoute r = gl_router_sysctl(&gProfile, name, oldp, oldlenp);
        if (r == GL_ROUTE_OK) return 0;
        if (r == GL_ROUTE_NOMEM) { errno = ENOMEM; return -1; }
    }
    return orig_sysctlbyname(name, oldp, oldlenp, newp, newlen);
}

/* Second argument is UNVERIFIED on iOS 16.7 (runtime behaviour NOT tested); it is pointer-sized so x1
 * is preserved on arm64/arm64e whether or not the real callee reads it. Routed keys ignore it. */
typedef CFTypeRef (*MGCopyAnswerFn)(CFStringRef key, void *options);
static MGCopyAnswerFn orig_MGCopyAnswer;
static CFTypeRef hook_MGCopyAnswer(CFStringRef key, void *options) {
    if (key && CFGetTypeID(key) == CFStringGetTypeID()) {
        char k[32], v[64];
        if (CFStringGetCString(key, k, sizeof k, kCFStringEncodingUTF8) &&
            gl_router_mg_string(&gProfile, k, v, sizeof v) == GL_ROUTE_OK) {
            CFStringRef s = CFStringCreateWithCString(kCFAllocatorDefault, v, kCFStringEncodingUTF8);
            if (s) return s;
        }
    }
    return orig_MGCopyAnswer(key, options);
}

static void install_c_hooks(void) {
    MSHookFunction((void *)uname, (void *)hook_uname, (void **)&orig_uname);
    MSHookFunction((void *)sysctlbyname, (void *)hook_sysctlbyname, (void **)&orig_sysctlbyname);
    void *mg = dlopen("/usr/lib/libMobileGestalt.dylib", RTLD_LAZY | RTLD_NOLOAD);
    if (!mg) mg = dlopen("/usr/lib/libMobileGestalt.dylib", RTLD_LAZY);
    void *sym = mg ? dlsym(mg, "MGCopyAnswer") : NULL;
    if (sym) MSHookFunction(sym, (void *)hook_MGCopyAnswer, (void **)&orig_MGCopyAnswer);
    else os_log(OS_LOG_DEFAULT, "ghostlify event=mg_symbol_missing");
}

/* ---- Objective-C hooks -------------------------------------------------- */

%hook UIDevice
- (NSString *)systemVersion {
    char buf[32];
    if (gl_format_version(&gProfile, buf, sizeof buf) < 0) return %orig;
    NSString *s = [NSString stringWithUTF8String:buf];
    return s ?: %orig;
}
%end

%hook NSProcessInfo
- (NSOperatingSystemVersion)operatingSystemVersion {
    NSOperatingSystemVersion v;
    v.majorVersion = gProfile.os_major;
    v.minorVersion = gProfile.os_minor;
    v.patchVersion = gProfile.os_patch;
    return v;
}
- (BOOL)isOperatingSystemAtLeastVersion:(NSOperatingSystemVersion)v {
    return gl_router_os_at_least(&gProfile, (long)v.majorVersion, (long)v.minorVersion,
                                 (long)v.patchVersion) ? YES : NO;
}
%end

/* ---- entry point ---------------------------------------------------------
 * Decision is made once per process and is final. Skipped or passthrough
 * processes install no hooks at all (fail closed). */
%ctor {
    @autoreleasepool {
        NSBundle *mb = [NSBundle mainBundle];
        const char *bid = mb.bundleIdentifier.UTF8String;
        const char *bpath = mb.bundlePath.UTF8String;
        if (!gl_should_inject(bid, bpath)) {
            os_log_debug(OS_LOG_DEFAULT, "ghostlify event=skip");
            return;
        }
        GLProfile p;
        if (!gl_resolve_bounded(&p)) {
            os_log(OS_LOG_DEFAULT, "ghostlify event=passthrough");
            return;
        }
        gProfile = p;
        install_c_hooks();
        %init;
        os_log(OS_LOG_DEFAULT, "ghostlify event=active");
    }
}
