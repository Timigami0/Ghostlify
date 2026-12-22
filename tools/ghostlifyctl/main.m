/*
 * ghostlifyctl: Phase 1 debug helper (D-012). NOT the Phase 2 UI.
 * Manages ONLY the Ghostlify-owned plist (src/GLStoreFile.h) and, for `probe`, calls the
 * documented libCrane API. Plain key=value output on stdout; diagnostics on stderr.
 * Exit codes: 0 ok, 1 usage, 2 refused/invalid input, 3 runtime failure.
 * Device only; cannot run on Linux; NOT tested on device.
 */
#import <Foundation/Foundation.h>
#import <libCrane.h> /* local-only header under $THEOS/include, never in git (D-003) */
#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <signal.h>
#include "GLProfile.h"
#include "GLStore.h"
#include "GLStoreFile.h"

enum { EX_OK_ = 0, EX_USAGE_ = 1, EX_REFUSED_ = 2, EX_RUNTIME_ = 3 };

#define PROBE_KEY @"ghostlify.probe"

static int usage(void) {
    fputs("usage:\n"
          "  ghostlifyctl probe [--app <bundleId>] [--write-test]\n"
          "      read-only by default; --write-test TEMPORARILY modifies Crane container settings\n"
          "      of the app's active container and always tries to restore them\n"
          "  ghostlifyctl set <bundleId> <containerId|--active> <machine> <osVersion>\n"
          "  ghostlifyctl get <bundleId> <containerId|--active>\n"
          "  ghostlifyctl clear <bundleId> <containerId|--active>\n"
          "  ghostlifyctl list\n"
          "exit: 0 ok, 1 usage, 2 refused/invalid, 3 runtime failure\n", stderr);
    return EX_USAGE_;
}

static int err_out(int code, const char *what) {
    fprintf(stderr, "error=%s\n", what);
    return code;
}

static NSString *active_container(CraneManager *crane, NSString *app) {
    NSString *c = [crane activeContainerIdentifierForApplicationWithIdentifier:app];
    return ([c isKindOfClass:NSString.class] && c.length > 0) ? c : nil;
}

/* Resolves "<containerId>" or the literal "--active" into out (fail closed). */
static int resolve_container(const char *bundle, const char *arg, char *out, size_t outlen) {
    if (strcmp(arg, "--active") != 0) {
        if (!gl_store_id_valid(arg) || strlen(arg) >= outlen) return err_out(EX_REFUSED_, "container_id_invalid");
        strcpy(out, arg);
        return EX_OK_;
    }
    if (!gl_store_id_valid(bundle)) return err_out(EX_REFUSED_, "bundle_id_invalid");
    CraneManager *crane = [CraneManager sharedManager];
    if (!crane) return err_out(EX_RUNTIME_, "crane_unavailable");
    NSString *c = active_container(crane, [NSString stringWithUTF8String:bundle]);
    if (!c) return err_out(EX_RUNTIME_, "no_active_container");
    const char *u = c.UTF8String;
    if (!u || !gl_store_id_valid(u) || strlen(u) >= outlen) return err_out(EX_REFUSED_, "active_container_id_unstorable");
    strcpy(out, u);
    return EX_OK_;
}

static int map_store_result(GLStoreResult r, int err) {
    switch (r) {
        case GL_STORE_HIT: return EX_OK_;
        case GL_STORE_BAD_ARG: return err_out(EX_REFUSED_, "id_or_argument_invalid");
        case GL_STORE_INVALID: return err_out(EX_REFUSED_, "tuple_or_store_file_invalid");
        case GL_STORE_UNREADABLE:
            if (err != 0) fprintf(stderr, "error=store_io errno=%d\n", err);
            else fputs("error=store_io\n", stderr); /* errno not exposed by GLStoreLookup/ListKeys */
            return EX_RUNTIME_;
        case GL_STORE_MISS:
        default: return EX_OK_;
    }
}

static int cmd_probe(int argc, char **argv) {
    const char *app = NULL;
    int writeTest = 0;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--app") == 0 && i + 1 < argc) app = argv[++i];
        else if (strcmp(argv[i], "--write-test") == 0) writeTest = 1;
        else return usage();
    }
    if (writeTest && !app) return err_out(EX_USAGE_, "write_test_requires_app");
    if (app && !gl_store_id_valid(app)) return err_out(EX_REFUSED_, "bundle_id_invalid");

    NSString *path = GLStorePlistPath();
    NSArray<NSString *> *keys = nil;
    GLStoreResult sr = GLStoreListKeys(path, &keys);
    printf("store_path=%s\n", path.UTF8String ? path.UTF8String : "(unresolved)");
    printf("store_state=%s\n", sr == GL_STORE_HIT ? "ok" : sr == GL_STORE_MISS ? "missing"
                              : sr == GL_STORE_UNREADABLE ? "unreadable" : "invalid");
    if (sr == GL_STORE_HIT) printf("store_entries=%lu\n", (unsigned long)keys.count);

    CraneManager *crane = [CraneManager sharedManager];
    printf("crane_manager=%s\n", crane ? "available" : "unavailable");
    if (!crane) return EX_RUNTIME_;

    NSArray *nonDefault = [crane identfiersOfApplicationsThatHaveNonDefaultContainers];
    if ([nonDefault isKindOfClass:NSArray.class])
        printf("crane_apps_with_nondefault_containers=%lu\n", (unsigned long)nonDefault.count);
    if (!app) return EX_OK_;

    NSString *appID = [NSString stringWithUTF8String:app];
    printf("app_supported_by_crane=%s\n", [crane isApplicationSupportedByCrane:appID] ? "yes" : "no");
    NSArray *containers = [crane containerIdentifiersOfApplicationWithIdentifier:appID];
    if ([containers isKindOfClass:NSArray.class]) printf("app_container_count=%lu\n", (unsigned long)containers.count);
    NSString *active = active_container(crane, appID);
    printf("active_container=%s\n", active ? active.UTF8String : "(none)");
    if (!writeTest) return EX_OK_;

    fputs("WARNING: --write-test temporarily modifies Crane container settings of this app's\n"
          "active container (adds key ghostlify.probe, then restores the original dictionary).\n", stderr);
    if (!active) { puts("write_test=ERROR"); return err_out(EX_RUNTIME_, "no_active_container"); }
    NSDictionary *orig = [crane containerSettingsForContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
    if (![orig isKindOfClass:NSDictionary.class]) {
        /* Cannot prove a faithful restore from a nil/odd original: refuse to write. */
        puts("write_test=ERROR");
        return err_out(EX_RUNTIME_, "original_settings_not_a_dictionary");
    }
    NSString *token = [NSString stringWithFormat:@"probe-%d", (int)getpid()];
    NSMutableDictionary *modified = [orig mutableCopy];
    modified[PROBE_KEY] = token;
    const char *verdict = "ERROR";
    int restoreOK = 0;
    /* N5: Ctrl-C/kill must not skip the restore; dispositions are put back after it is verified. */
    void (*oldInt)(int) = signal(SIGINT, SIG_IGN);
    void (*oldTerm)(int) = signal(SIGTERM, SIG_IGN);
    void (*oldHup)(int) = signal(SIGHUP, SIG_IGN);
    @try {
        [crane setContainerSettings:modified forContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
        NSDictionary *back = [crane containerSettingsForContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
        if ([back isKindOfClass:NSDictionary.class])
            verdict = [back[PROBE_KEY] isEqual:token] ? "PERSISTED" : "NOT_PERSISTED";
    } @catch (id e) {
        verdict = "ERROR";
    }
    @try {
        [crane setContainerSettings:orig forContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
        NSDictionary *after = [crane containerSettingsForContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
        restoreOK = [after isKindOfClass:NSDictionary.class] && [after isEqualToDictionary:orig];
    } @catch (id e) {
        restoreOK = 0;
    }
    signal(SIGINT, oldInt);
    signal(SIGTERM, oldTerm);
    signal(SIGHUP, oldHup);
    printf("write_test=%s\n", verdict);
    printf("restore=%s\n", restoreOK ? "ok" : "FAILED");
    if (!restoreOK) return err_out(EX_RUNTIME_, "restore_failed_check_crane_container_settings");
    return strcmp(verdict, "ERROR") == 0 ? EX_RUNTIME_ : EX_OK_;
}

static int cmd_set(int argc, char **argv) {
    if (argc != 4) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != EX_OK_) return rc;
    int err = 0;
    GLStoreResult r = GLStoreWrite(GLStorePlistPath(), argv[0], cid, argv[2], argv[3], &err);
    rc = map_store_result(r, err);
    if (rc == EX_OK_) puts("result=set");
    return rc;
}

static int cmd_get(int argc, char **argv) {
    if (argc != 2) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != EX_OK_) return rc;
    GLProfile p;
    GLStoreResult r = GLStoreLookup(GLStorePlistPath(), argv[0], cid, &p);
    if (r == GL_STORE_HIT) {
        printf("found=yes\nmachine=%s\nmarketing=%s\nmodel=%s\nos_version=%d.%d.%d\n",
               p.machine, p.marketing, p.model, p.os_major, p.os_minor, p.os_patch);
        return EX_OK_;
    }
    if (r == GL_STORE_MISS) { puts("found=no"); return EX_OK_; }
    return map_store_result(r, 0);
}

static int cmd_clear(int argc, char **argv) {
    if (argc != 2) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != EX_OK_) return rc;
    int err = 0;
    GLStoreResult r = GLStoreWrite(GLStorePlistPath(), argv[0], cid, NULL, NULL, &err);
    rc = map_store_result(r, err);
    if (rc == EX_OK_) puts(r == GL_STORE_MISS ? "result=absent" : "result=cleared");
    return rc;
}

static int cmd_list(int argc, char **argv) {
    (void)argv;
    if (argc != 0) return usage();
    NSArray<NSString *> *keys = nil;
    GLStoreResult r = GLStoreListKeys(GLStorePlistPath(), &keys);
    if (r == GL_STORE_MISS) { puts("entries=0"); return EX_OK_; }
    if (r != GL_STORE_HIT) return map_store_result(r, 0);
    printf("entries=%lu\n", (unsigned long)keys.count);
    for (NSString *k in keys) printf("entry=%s\n", k.UTF8String);
    return EX_OK_;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 2) return usage();
        const char *cmd = argv[1];
        if (strcmp(cmd, "probe") == 0) return cmd_probe(argc - 2, argv + 2);
        if (strcmp(cmd, "set") == 0) return cmd_set(argc - 2, argv + 2);
        if (strcmp(cmd, "get") == 0) return cmd_get(argc - 2, argv + 2);
        if (strcmp(cmd, "clear") == 0) return cmd_clear(argc - 2, argv + 2);
        if (strcmp(cmd, "list") == 0) return cmd_list(argc - 2, argv + 2);
        return usage();
    }
}
