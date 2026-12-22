/*
 * ghostlifyctl: Phase 1 debug helper (D-012). NOT the Phase 2 UI.
 * Manages ONLY the Ghostlify-owned plist (src/GLStoreFile.h) and, for `probe` and `--active`,
 * calls the documented libCrane API. Plain key=value output on stdout; diagnostics on stderr.
 * Exit codes: 0 ok, 1 usage, 2 refused/invalid input, 3 runtime failure.
 * This file is device only. The `--global` commands are in src/GLCtlGlobal.h, which is
 * host-tested (tests/test_store.c) and NOT run on a device.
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
#include "GLCtlGlobal.h"

#define PROBE_KEY @"ghostlify.probe"

static int usage(void) {
    fputs("usage:\n"
          "  ghostlifyctl probe [--app <bundleId>] [--write-test]\n"
          "      read-only by default; --write-test TEMPORARILY modifies Crane container settings\n"
          "      of the app's active container and always tries to restore them\n"
          "  ghostlifyctl set <bundleId> <containerId|--active> <machine> <osVersion>\n"
          "  ghostlifyctl get <bundleId> <containerId|--active>\n"
          "  ghostlifyctl clear <bundleId> <containerId|--active>\n"
          "  ghostlifyctl set --global <machine> <osVersion>\n"
          "  ghostlifyctl get --global\n"
          "  ghostlifyctl clear --global\n"
          "      the shared profile that Global mode applies to containers that have their own\n"
          "  ghostlifyctl list\n"
          "exit: 0 ok, 1 usage, 2 refused/invalid, 3 runtime failure\n", stderr);
    return GL_CTL_USAGE;
}

static int err_out(int code, const char *what) {
    return gl_ctl_fail(stderr, code, what);
}

static NSString *active_container(CraneManager *crane, NSString *app) {
    NSString *c = [crane activeContainerIdentifierForApplicationWithIdentifier:app];
    return ([c isKindOfClass:NSString.class] && c.length > 0) ? c : nil;
}

/* Resolves "<containerId>" or the literal "--active" into out (fail closed). */
static int resolve_container(const char *bundle, const char *arg, char *out, size_t outlen) {
    if (strcmp(arg, "--active") != 0) {
        if (!gl_store_id_valid(arg) || strlen(arg) >= outlen) return err_out(GL_CTL_REFUSED, "container_id_invalid");
        strcpy(out, arg);
        return GL_CTL_OK;
    }
    if (!gl_store_id_valid(bundle)) return err_out(GL_CTL_REFUSED, "bundle_id_invalid");
    CraneManager *crane = [CraneManager sharedManager];
    if (!crane) return err_out(GL_CTL_RUNTIME, "crane_unavailable");
    NSString *c = active_container(crane, [NSString stringWithUTF8String:bundle]);
    if (!c) return err_out(GL_CTL_RUNTIME, "no_active_container");
    const char *u = c.UTF8String;
    if (!u || !gl_store_id_valid(u) || strlen(u) >= outlen) return err_out(GL_CTL_REFUSED, "active_container_id_unstorable");
    strcpy(out, u);
    return GL_CTL_OK;
}

static int cmd_probe(int argc, char **argv) {
    const char *app = NULL;
    int writeTest = 0;
    for (int i = 0; i < argc; i++) {
        if (strcmp(argv[i], "--app") == 0 && i + 1 < argc) app = argv[++i];
        else if (strcmp(argv[i], "--write-test") == 0) writeTest = 1;
        else return usage();
    }
    if (writeTest && !app) return err_out(GL_CTL_USAGE, "write_test_requires_app");
    if (app && !gl_store_id_valid(app)) return err_out(GL_CTL_REFUSED, "bundle_id_invalid");

    NSString *path = GLStorePlistPath();
    NSArray<NSString *> *keys = nil;
    GLStoreResult sr = GLStoreListKeys(path, &keys);
    printf("store_path=%s\n", path.UTF8String ? path.UTF8String : "(unresolved)");
    printf("store_state=%s\n", sr == GL_STORE_HIT ? "ok" : sr == GL_STORE_MISS ? "missing"
                              : sr == GL_STORE_UNREADABLE ? "unreadable" : "invalid");
    if (sr == GL_STORE_HIT) printf("store_entries=%lu\n", (unsigned long)keys.count);

    CraneManager *crane = [CraneManager sharedManager];
    printf("crane_manager=%s\n", crane ? "available" : "unavailable");
    if (!crane) return GL_CTL_RUNTIME;

    NSArray *nonDefault = [crane identfiersOfApplicationsThatHaveNonDefaultContainers];
    if ([nonDefault isKindOfClass:NSArray.class])
        printf("crane_apps_with_nondefault_containers=%lu\n", (unsigned long)nonDefault.count);
    if (!app) return GL_CTL_OK;

    NSString *appID = [NSString stringWithUTF8String:app];
    printf("app_supported_by_crane=%s\n", [crane isApplicationSupportedByCrane:appID] ? "yes" : "no");
    NSArray *containers = [crane containerIdentifiersOfApplicationWithIdentifier:appID];
    if ([containers isKindOfClass:NSArray.class]) printf("app_container_count=%lu\n", (unsigned long)containers.count);
    NSString *active = active_container(crane, appID);
    printf("active_container=%s\n", active ? active.UTF8String : "(none)");
    if (!writeTest) return GL_CTL_OK;

    fputs("WARNING: --write-test temporarily modifies Crane container settings of this app's\n"
          "active container (adds key ghostlify.probe, then restores the original dictionary).\n", stderr);
    if (!active) { puts("write_test=ERROR"); return err_out(GL_CTL_RUNTIME, "no_active_container"); }
    NSDictionary *orig = [crane containerSettingsForContainerWithIdentifier:active ofApplicationWithIdentifier:appID];
    if (![orig isKindOfClass:NSDictionary.class]) {
        /* Cannot prove a faithful restore from a nil/odd original: refuse to write. */
        puts("write_test=ERROR");
        return err_out(GL_CTL_RUNTIME, "original_settings_not_a_dictionary");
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
    if (!restoreOK) return err_out(GL_CTL_RUNTIME, "restore_failed_check_crane_container_settings");
    return strcmp(verdict, "ERROR") == 0 ? GL_CTL_RUNTIME : GL_CTL_OK;
}

static int cmd_set(int argc, char **argv) {
    if (argc != 4) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != GL_CTL_OK) return rc;
    int err = 0;
    GLStoreResult r = GLStoreWrite(GLStorePlistPath(), argv[0], cid, argv[2], argv[3], &err);
    rc = gl_ctl_store_result(r, err, stderr);
    if (rc == GL_CTL_OK) puts("result=set");
    return rc;
}

static int cmd_get(int argc, char **argv) {
    if (argc != 2) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != GL_CTL_OK) return rc;
    GLProfile p;
    GLStoreResult r = GLStoreLookup(GLStorePlistPath(), argv[0], cid, &p);
    if (r == GL_STORE_HIT) {
        gl_ctl_print_profile(stdout, &p);
        return GL_CTL_OK;
    }
    if (r == GL_STORE_MISS) { puts("found=no"); return GL_CTL_OK; }
    return gl_ctl_store_result(r, 0, stderr);
}

static int cmd_clear(int argc, char **argv) {
    if (argc != 2) return usage();
    char cid[GL_STORE_ID_MAX + 1];
    int rc = resolve_container(argv[0], argv[1], cid, sizeof cid);
    if (rc != GL_CTL_OK) return rc;
    int err = 0;
    GLStoreResult r = GLStoreWrite(GLStorePlistPath(), argv[0], cid, NULL, NULL, &err);
    rc = gl_ctl_store_result(r, err, stderr);
    if (rc == GL_CTL_OK) puts(r == GL_STORE_MISS ? "result=absent" : "result=cleared");
    return rc;
}

static int cmd_list(int argc, char **argv) {
    (void)argv;
    if (argc != 0) return usage();
    NSArray<NSString *> *keys = nil;
    GLStoreResult r = GLStoreListKeys(GLStorePlistPath(), &keys);
    if (r == GL_STORE_MISS) { puts("entries=0"); return GL_CTL_OK; }
    if (r != GL_STORE_HIT) return gl_ctl_store_result(r, 0, stderr);
    printf("entries=%lu\n", (unsigned long)keys.count);
    for (NSString *k in keys) printf("entry=%s\n", k.UTF8String);
    return GL_CTL_OK;
}

static int cmd_global(const char *cmd, int argc, char **argv) {
    int rc;
    @try {
        rc = gl_ctl_global(cmd, argc, argv, GLStorePlistPath().fileSystemRepresentation, stdout, stderr);
    } @catch (id e) {
        return err_out(GL_CTL_RUNTIME, "store_exception");
    }
    return rc == GL_CTL_USAGE ? usage() : rc;
}

int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc < 2) return usage();
        const char *cmd = argv[1];
        if (gl_ctl_is_global(cmd, argc - 2, argv + 2)) return cmd_global(cmd, argc - 3, argv + 3);
        if (strcmp(cmd, "probe") == 0) return cmd_probe(argc - 2, argv + 2);
        if (strcmp(cmd, "set") == 0) return cmd_set(argc - 2, argv + 2);
        if (strcmp(cmd, "get") == 0) return cmd_get(argc - 2, argv + 2);
        if (strcmp(cmd, "clear") == 0) return cmd_clear(argc - 2, argv + 2);
        if (strcmp(cmd, "list") == 0) return cmd_list(argc - 2, argv + 2);
        return usage();
    }
}
