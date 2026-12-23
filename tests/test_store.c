#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "check.h"
#include "GLStore.h"
#include "GLStoreRoot.h" /* private core, on the test stand-in tests/CoreFoundation/ */
#include "GLCtlGlobal.h"
#include "GLSharedUI.h"

/* CHECK with a case label, for checks inside shared helpers. */
#define CHECKM(c, label) do { if (c) g_pass++; else { g_fail++; \
    printf("FAIL %s:%d: [%s] %s\n", __FILE__, __LINE__, (label), #c); } } while (0)

static int allowed(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '.' || c == '_' || c == '-';
}

static int all_zero(const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) if (b[i]) return 0;
    return 1;
}

static void fill_id(char *dst, size_t n) { /* n chars of 'a' + NUL */
    memset(dst, 'a', n);
    dst[n] = '\0';
}

/* ---- GLStoreRoot.h: real files in a temp directory ---- */

#define HEAD "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist version=\"1.0\">\n"
#define TAIL "\n</plist>\n"
#define ENTRY "<dict><key>machine</key><string>iPhone11,2</string><key>osVersion</key><string>16.5</string></dict>"
#define ONE_ENTRY "<key>entries</key><dict><key>com.a|c1</key>" ENTRY "</dict>"
#define V1 "<key>version</key><integer>1</integer>"
#define MACHINE "iPhone11,2"
#define OS "16.5"
#define SENTINEL (-12345)

static char dir[256];

static const char *path_of(const char *name) {
    static char p[4][400];
    static int i;
    i = (i + 1) % 4;
    snprintf(p[i], sizeof p[i], "%s/%s", dir, name);
    return p[i];
}

static void put(const char *path, const void *bytes, size_t n) {
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(bytes, 1, n, f) != n || fclose(f) != 0) { printf("setup failed: %s\n", path); exit(2); }
}
static void put_text(const char *path, const char *text) { put(path, text, strlen(text)); }

typedef struct { char b[GL_STORE_MAX_BYTES + 4096]; long n; } Snap;

static void snap(const char *path, Snap *s) {
    FILE *f = fopen(path, "rb");
    s->n = -1;
    if (!f) return;
    s->n = (long)fread(s->b, 1, sizeof s->b, f);
    fclose(f);
}
static int same_bytes(const char *path, const Snap *before) {
    static Snap now;
    snap(path, &now);
    return now.n >= 0 && now.n == before->n && memcmp(now.b, before->b, (size_t)now.n) == 0;
}
static int exists(const char *path) { struct stat st; return lstat(path, &st) == 0; }

static int no_tmp(void) {
    DIR *d = opendir(dir);
    if (!d) return 0;
    int found = 0;
    for (struct dirent *e; (e = readdir(d)) != NULL;)
        if (strncmp(e->d_name, ".com.timigami.ghostlify.tmp.", 28) == 0) found = 1;
    closedir(d);
    return !found;
}

/* Owned root of a valid file, or NULL. */
static CFDictionaryRef load(const char *path) {
    CFDictionaryRef root = NULL;
    return gl_root_load(path, &root, NULL) == GL_STORE_HIT ? root : NULL;
}

/* The raw stored uiMode equals want; want == NULL means the key is absent. */
static int stored_mode(const char *path, const char *want) {
    CFDictionaryRef root = load(path);
    if (!root) return 0;
    CFTypeRef v = CFDictionaryGetValue(root, CFSTR("uiMode"));
    CFStringRef w = want ? CFStringCreateWithCString(kCFAllocatorDefault, want, kCFStringEncodingUTF8) : NULL;
    int ok = want ? (v && CFEqual(v, w)) : !v;
    if (w) CFRelease(w);
    CFRelease(root);
    return ok;
}

/* entries holds exactly n items, and key (if non-NULL) maps to machine/osVersion. */
static int entry_is(const char *path, long n, const char *key, const char *machine, const char *os) {
    CFDictionaryRef root = load(path);
    if (!root) return 0;
    CFDictionaryRef ents = CFDictionaryGetValue(root, CFSTR("entries"));
    int ok = CFDictionaryGetCount(ents) == n;
    if (ok && key) {
        CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingUTF8);
        CFDictionaryRef e = CFDictionaryGetValue(ents, k);
        CFStringRef m = CFStringCreateWithCString(kCFAllocatorDefault, machine, kCFStringEncodingUTF8);
        CFStringRef o = CFStringCreateWithCString(kCFAllocatorDefault, os, kCFStringEncodingUTF8);
        ok = e && CFDictionaryGetCount(e) == 2 && CFEqual(CFDictionaryGetValue(e, CFSTR("machine")), m) &&
             CFEqual(CFDictionaryGetValue(e, CFSTR("osVersion")), o);
        CFRelease(k); CFRelease(m); CFRelease(o);
    }
    CFRelease(root);
    return ok;
}

/* The unknown keys written by KEEP are still there with the same values. */
#define KEEP "<key>x-note</key><string>a &amp; &lt;b&gt;</string><key>x-num</key><real>1.5</real>" \
             "<key>x-dict</key><dict><key>on</key><true/><key>n</key><integer>7</integer></dict>"
static int extras_kept(const char *path, const char *original) {
    CFDataRef data = CFDataCreate(kCFAllocatorDefault, (const UInt8 *)original, (CFIndex)strlen(original));
    CFDictionaryRef a = CFPropertyListCreateWithData(kCFAllocatorDefault, data, kCFPropertyListImmutable, NULL, NULL);
    CFDictionaryRef b = load(path);
    int ok = a && b;
    const char *names[] = { "x-note", "x-num", "x-dict" };
    for (int i = 0; ok && i < 3; i++) {
        CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, names[i], kCFStringEncodingUTF8);
        CFTypeRef va = CFDictionaryGetValue(a, k), vb = CFDictionaryGetValue(b, k);
        ok = va && vb && CFEqual(va, vb);
        CFRelease(k);
    }
    if (a) CFRelease(a);
    if (b) CFRelease(b);
    CFRelease(data);
    return ok;
}

static GLStoreResult set_entry(const char *path, const char *bundle, const char *cid) {
    return gl_root_write_entry(path, bundle, cid, MACHINE, OS, NULL);
}
static GLStoreResult clear_entry(const char *path, const char *bundle, const char *cid) {
    return gl_root_write_entry(path, bundle, cid, NULL, NULL, NULL);
}

static void test_mode_read(void) {
    const char *p = path_of("mode.plist");
    int g = 1;
    CHECK(gl_root_read_mode(p, &g) == GL_STORE_MISS && g == 0);
    struct { const char *label, *value; int global; } cases[] = {
        { "no key", "", 0 },
        { "local", "<key>uiMode</key><string>local</string>", 0 },
        { "global", "<key>uiMode</key><string>global</string>", 1 },
        { "unknown value", "<key>uiMode</key><string>both</string>", 0 },
        { "wrong case", "<key>uiMode</key><string>Global</string>", 0 },
        { "empty string", "<key>uiMode</key><string/>", 0 },
        { "boolean", "<key>uiMode</key><true/>", 0 },
        { "integer", "<key>uiMode</key><integer>1</integer>", 0 },
        { "dict", "<key>uiMode</key><dict><key>global</key><string>global</string></dict>", 0 },
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; i++) {
        char xml[1024];
        snprintf(xml, sizeof xml, HEAD "<dict>" V1 ONE_ENTRY "%s</dict>" TAIL, cases[i].value);
        put_text(p, xml);
        g = !cases[i].global;
        CHECKM(gl_root_read_mode(p, &g) == GL_STORE_HIT, cases[i].label);
        CHECKM(g == cases[i].global, cases[i].label);
    }
    unlink(p);
}

static void test_mode_write(void) {
    const char *p = path_of("write.plist");
    int g = 0;
    const char *bad[] = { NULL, "", "Global", "both", "local " };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++)
        CHECK(gl_root_write_mode(p, bad[i], NULL) == GL_STORE_BAD_ARG && !exists(p));

    /* missing file is created */
    CHECK(gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    CHECK(gl_root_read_mode(p, &g) == GL_STORE_HIT && g == 1);
    CHECK(entry_is(p, 0, NULL, NULL, NULL));
    CHECK(gl_root_write_mode(p, "local", NULL) == GL_STORE_HIT);
    CHECK(gl_root_read_mode(p, &g) == GL_STORE_HIT && g == 0 && stored_mode(p, "local"));
    static Snap before;
    snap(p, &before);
    CHECK(gl_root_write_mode(p, "Global", NULL) == GL_STORE_BAD_ARG && same_bytes(p, &before));

    /* mode write leaves entries identical */
    CHECK(set_entry(p, "com.a", "c1") == GL_STORE_HIT && set_entry(p, "com.b", "c2") == GL_STORE_HIT);
    CFDictionaryRef a = load(p);
    CHECK(gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    CFDictionaryRef b = load(p);
    CHECK(a && b && CFEqual(CFDictionaryGetValue(a, CFSTR("entries")), CFDictionaryGetValue(b, CFSTR("entries"))));
    CHECK(entry_is(p, 2, "com.a|c1", MACHINE, OS) && no_tmp());
    if (a) CFRelease(a);
    if (b) CFRelease(b);
    unlink(p);
}

/* CLI-style set/replace/clear after a mode was stored: the mode never changes. */
static void test_preserve(const char *mode) {
    const char *p = path_of("keep.plist");
    CHECK(gl_root_write_mode(p, mode, NULL) == GL_STORE_HIT);
    CHECKM(set_entry(p, "com.a", "c1") == GL_STORE_HIT, "set first");
    CHECKM(stored_mode(p, mode) && entry_is(p, 1, "com.a|c1", MACHINE, OS), mode);
    CHECKM(set_entry(p, "com.b", "c2") == GL_STORE_HIT, "set second");
    CHECKM(stored_mode(p, mode) && entry_is(p, 2, "com.a|c1", MACHINE, OS), mode);
    CHECKM(gl_root_write_entry(p, "com.a", "c1", "iPhone10,3", "15.4", NULL) == GL_STORE_HIT, "replace");
    CHECKM(stored_mode(p, mode) && entry_is(p, 2, "com.a|c1", "iPhone10,3", "15.4"), mode);
    CHECKM(entry_is(p, 2, "com.b|c2", MACHINE, OS), "other entry intact after replace");
    CHECKM(clear_entry(p, "com.a", "c1") == GL_STORE_HIT, "clear one of two");
    CHECKM(stored_mode(p, mode) && entry_is(p, 1, "com.b|c2", MACHINE, OS), mode);
    static Snap before;
    snap(p, &before);
    CHECKM(clear_entry(p, "com.a", "c1") == GL_STORE_MISS, "clear absent");
    CHECKM(same_bytes(p, &before), "clear absent writes nothing");
    CHECKM(clear_entry(p, "com.b", "c2") == GL_STORE_HIT, "clear last");
    CHECKM(stored_mode(p, mode) && entry_is(p, 0, NULL, NULL, NULL), mode);
    CHECK(no_tmp());
    unlink(p);
}

static void test_no_mode_and_extras(void) {
    const char *p = path_of("extra.plist");
    CHECK(clear_entry(p, "com.a", "c1") == GL_STORE_MISS && !exists(p));
    int err = SENTINEL;
    CHECK(gl_root_write_entry(p, "com.a", "c1", MACHINE, OS, &err) == GL_STORE_HIT && err == ENOENT);
    CHECK(stored_mode(p, NULL) && entry_is(p, 1, "com.a|c1", MACHINE, OS));
    CHECK(set_entry(p, "com.b", "c2") == GL_STORE_HIT && clear_entry(p, "com.a", "c1") == GL_STORE_HIT);
    CHECK(stored_mode(p, NULL)); /* a file without uiMode does not gain one */

    static const char xml[] = HEAD "<dict>" V1 ONE_ENTRY KEEP "</dict>" TAIL;
    put_text(p, xml);
    CHECK(set_entry(p, "com.b", "c2") == GL_STORE_HIT);
    CHECKM(extras_kept(p, xml), "extras after set");
    CHECK(clear_entry(p, "com.b", "c2") == GL_STORE_HIT);
    CHECKM(extras_kept(p, xml), "extras after clear");
    put_text(p, xml);
    CHECK(gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    CHECKM(extras_kept(p, xml), "extras after mode write");
    CHECK(entry_is(p, 1, "com.a|c1", MACHINE, OS));
    unlink(p);
}

/* Every writer refuses with `want`, and no temp file is left. */
static void writers_refuse(const char *p, GLStoreResult want, const char *label) {
    CHECKM(set_entry(p, "com.b", "c2") == want, label);
    CHECKM(clear_entry(p, "com.a", "c1") == want, label);
    CHECKM(gl_root_write_mode(p, "global", NULL) == want, label);
    CHECKM(no_tmp(), label);
    int g = 1;
    CHECKM(gl_root_read_mode(p, &g) == want && g == 0, label);
}

static void refuse_bytes(const void *bytes, size_t n, const char *label) {
    const char *p = path_of("bad.plist");
    static Snap before;
    put(p, bytes, n);
    snap(p, &before);
    writers_refuse(p, GL_STORE_INVALID, label);
    CHECKM(same_bytes(p, &before), label);
    unlink(p);
}
static void refuse_text(const char *text, const char *label) { refuse_bytes(text, strlen(text), label); }

#define ROOT(body) HEAD "<dict>" body "</dict>" TAIL
#define MODE_G "<key>uiMode</key><string>global</string>"

static void test_refusals(void) {
    refuse_bytes("\x00\xff\x13garbage<<", 12, "garbage bytes");
    refuse_bytes("", 0, "empty file");
    refuse_text(HEAD "<dict>" V1 ONE_ENTRY MODE_G, "truncated");
    refuse_text(HEAD "<string>x</string>" TAIL, "root not dict");
    refuse_text(ROOT(ONE_ENTRY MODE_G), "version missing");
    refuse_text(ROOT("<key>version</key><integer>2</integer>" ONE_ENTRY), "version 2");
    refuse_text(ROOT("<key>version</key><real>1.0</real>" ONE_ENTRY), "version real 1.0");
    refuse_text(ROOT("<key>version</key><true/>" ONE_ENTRY), "version true");
    refuse_text(ROOT("<key>version</key><string>1</string>" ONE_ENTRY), "version string");
    refuse_text(ROOT(V1 MODE_G), "entries missing");
    refuse_text(ROOT(V1 "<key>entries</key><string>x</string>"), "entries not dict");

    static char big[GL_STORE_MAX_BYTES + 2];
    static const char valid[] = ROOT(V1 ONE_ENTRY);
    memset(big, ' ', sizeof big);
    memcpy(big, valid, strlen(valid)); /* valid XML, one byte over the limit */
    refuse_bytes(big, GL_STORE_MAX_BYTES + 1, "oversize");

    /* symlink to a valid store: refused, link and target untouched */
    const char *target = path_of("target.plist"), *link = path_of("link.plist");
    static Snap before;
    put_text(target, valid);
    snap(target, &before);
    CHECK(symlink(target, link) == 0);
    writers_refuse(link, GL_STORE_UNREADABLE, "symlink");
    int err = SENTINEL;
    CHECK(gl_root_write_entry(link, "com.b", "c2", MACHINE, OS, &err) == GL_STORE_UNREADABLE && err == ELOOP);
    struct stat st;
    CHECK(lstat(link, &st) == 0 && S_ISLNK(st.st_mode));
    CHECK(same_bytes(target, &before));
    unlink(link);
    unlink(target);

    const char *d = path_of("adir");
    CHECK(mkdir(d, 0700) == 0);
    writers_refuse(d, GL_STORE_INVALID, "directory");
    CHECK(lstat(d, &st) == 0 && S_ISDIR(st.st_mode) && rmdir(d) == 0); /* rmdir: still empty */

    const char *f = path_of("fifo");
    CHECK(mkfifo(f, 0600) == 0);
    alarm(5); /* a blocking open would hang */
    writers_refuse(f, GL_STORE_INVALID, "fifo");
    alarm(0);
    CHECK(lstat(f, &st) == 0 && S_ISFIFO(st.st_mode));
    unlink(f);

    if (geteuid() == 0) {
        puts("NOTE: running as root, chmod 000 UNREADABLE writer case SKIPPED");
    } else {
        const char *l = path_of("locked.plist");
        put_text(l, valid);
        snap(l, &before);
        CHECK(chmod(l, 0) == 0);
        writers_refuse(l, GL_STORE_UNREADABLE, "chmod 000");
        CHECK(chmod(l, 0600) == 0 && same_bytes(l, &before));
        unlink(l);
    }

    const char *nodir = path_of("nodir"), *np = path_of("nodir/s.plist");
    err = SENTINEL;
    CHECK(gl_root_write_entry(np, "com.a", "c1", MACHINE, OS, &err) == GL_STORE_UNREADABLE && err == ENOENT);
    CHECK(clear_entry(np, "com.a", "c1") == GL_STORE_MISS);
    err = SENTINEL;
    CHECK(gl_root_write_mode(np, "global", &err) == GL_STORE_UNREADABLE && err == ENOENT);
    CHECK(!exists(nodir));

    CHECK(set_entry(NULL, "com.a", "c1") == GL_STORE_UNREADABLE);
    CHECK(gl_root_write_mode(NULL, "global", NULL) == GL_STORE_UNREADABLE);
}

/* A valid file close to the limit: a write that would exceed it changes nothing. */
static void test_grow_past_limit(void) {
    static char xml[GL_STORE_MAX_BYTES + 1];
    const char *p = path_of("full.plist");
    int n = snprintf(xml, sizeof xml, HEAD "<dict>" V1 ONE_ENTRY "<key>pad</key><string>");
    size_t tail = strlen("</string></dict>" TAIL);
    memset(xml + n, 'x', sizeof xml - 1 - (size_t)n - tail);
    strcpy(xml + sizeof xml - 1 - tail, "</string></dict>" TAIL);
    put_text(p, xml);
    static Snap before;
    snap(p, &before);
    CHECK(before.n == GL_STORE_MAX_BYTES);
    CHECK(set_entry(p, "com.b", "c2") == GL_STORE_INVALID);
    CHECK(gl_root_write_mode(p, "global", NULL) == GL_STORE_INVALID);
    CHECK(gl_root_write_global(p, "iPhone15,4", "17.2.1", NULL) == GL_STORE_INVALID);
    CHECK(same_bytes(p, &before) && no_tmp());
    unlink(p);
}

static void test_bad_args_and_perms(void) {
    const char *p = path_of("args.plist");
    static Snap before;
    int err = SENTINEL;
    for (int pass = 0; pass < 2; pass++) { /* 0: no file, 1: existing file */
        CHECK(gl_root_write_entry(p, "a|b", "c", MACHINE, OS, &err) == GL_STORE_BAD_ARG);
        CHECK(gl_root_write_entry(p, "a", "", MACHINE, OS, &err) == GL_STORE_BAD_ARG);
        CHECK(gl_root_write_entry(p, NULL, "c", NULL, NULL, &err) == GL_STORE_BAD_ARG);
        CHECK(gl_root_write_entry(p, "a/b", "c", "nope", "1", &err) == GL_STORE_BAD_ARG); /* ids first */
        CHECK(gl_root_write_entry(p, "a", "c", "iPhone99,9", OS, &err) == GL_STORE_INVALID);
        CHECK(gl_root_write_entry(p, "a", "c", MACHINE, "99.0", &err) == GL_STORE_INVALID);
        CHECK(gl_root_write_entry(p, "a", "c", MACHINE, "16.-1", &err) == GL_STORE_INVALID);
        CHECK(gl_root_write_entry(p, "a", "c", MACHINE, NULL, &err) == GL_STORE_INVALID);
        CHECK(err == SENTINEL);
        if (!pass) {
            CHECK(!exists(p));
            put_text(p, ROOT(V1 ONE_ENTRY));
            snap(p, &before);
        }
    }
    CHECK(same_bytes(p, &before));
    unlink(p);

    mode_t old = umask(077);
    struct stat st;
    CHECK(set_entry(p, "com.a", "c1") == GL_STORE_HIT);
    CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 0644);
    CHECK(chmod(p, 0600) == 0 && gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    CHECK(stat(p, &st) == 0 && (st.st_mode & 07777) == 0644);
    umask(old);
    unlink(p);
}

/* ---- gl_root_apply_mode: Local/Global routing ---- */

#define MODE_L "<key>uiMode</key><string>local</string>"
#define SHARED_KEY "<key>globalProfile</key>"
#define SHARED_DICT(body) SHARED_KEY "<dict>" body "</dict>"
#define S_MACHINE(v) "<key>machine</key><string>" v "</string>"
#define S_OS(v) "<key>osVersion</key><string>" v "</string>"
#define SHARED SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("17.2.1")) /* differs from OWN in every field */

static GLProfile own_p, shared_p;

/* Applies path to a container that resolved `own` with profile own_p. want_p NULL: zeroed. */
static void apply_is(const char *path, GLProviderResult own, GLProviderResult want, const GLProfile *want_p,
                     const char *label) {
    static Snap before;
    struct stat st;
    int regular = path && stat(path, &st) == 0 && S_ISREG(st.st_mode) && (st.st_mode & 0400);
    if (regular) snap(path, &before);
    GLProfile p = own_p;
    CHECKM(gl_root_apply_mode(path, own, &p) == want, label);
    CHECKM(want_p ? memcmp(&p, want_p, sizeof p) == 0 : zeroed(&p), label);
    if (regular) CHECKM(same_bytes(path, &before), label);
}

/* A valid v1 file made of the given extra top-level XML. */
static const char *apply_file(const char *extra) {
    static char xml[4096];
    const char *p = path_of("apply.plist");
    int n = snprintf(xml, sizeof xml, HEAD "<dict>" V1 ONE_ENTRY "%s</dict>" TAIL, extra);
    if (n < 0 || n >= (int)sizeof xml) { puts("setup: xml too long"); exit(2); }
    put_text(p, xml);
    return p;
}

/* The file cannot be used: a chosen container keeps its own profile, others stay as they were. */
static void apply_ignores(const char *path, const char *label) {
    apply_is(path, GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, label);
    apply_is(path, GL_PROVIDER_NONE, GL_PROVIDER_NONE, NULL, label);
    apply_is(path, GL_PROVIDER_ERROR, GL_PROVIDER_ERROR, NULL, label);
}
static void ignored_bytes(const void *bytes, size_t n, const char *label) {
    const char *p = path_of("ignored.plist");
    put(p, bytes, n);
    apply_ignores(p, label);
    unlink(p);
}
static void ignored_text(const char *text, const char *label) { ignored_bytes(text, strlen(text), label); }

typedef struct { GLFakeProvider fake; const char *path; } Routed;
static GLProviderResult routed_resolve(void *ctx, GLProfile *out) {
    Routed *r = ctx;
    GLProvider inner = gl_fake_provider(&r->fake);
    return gl_root_apply_mode(r->path, inner.resolve(inner.ctx, out), out);
}

static void test_apply_mode(void) {
    CHECK(strcmp(GL_STORE_GLOBAL_PROFILE_KEY, "globalProfile") == 0);
    CHECK(gl_profile_make(MACHINE, OS, &own_p) == GL_OK);
    CHECK(gl_profile_make("iPhone15,4", "17.2.1", &shared_p) == GL_OK);
    CHECK(strcmp(own_p.marketing, shared_p.marketing) && strcmp(own_p.machine, shared_p.machine) &&
          strcmp(own_p.model, shared_p.model) && own_p.os_major != shared_p.os_major &&
          own_p.os_minor != shared_p.os_minor && own_p.os_patch != shared_p.os_patch);

    /* Global + valid shared: chosen containers get it, others are never touched (C3) */
    const char *p = apply_file(MODE_G SHARED);
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &shared_p, "global shared, chosen");
    apply_is(p, GL_PROVIDER_NONE, GL_PROVIDER_NONE, NULL, "global shared, NONE");
    apply_is(p, GL_PROVIDER_ERROR, GL_PROVIDER_ERROR, NULL, "global shared, ERROR");
    CHECK(gl_root_apply_mode(p, GL_PROVIDER_OK, NULL) == GL_PROVIDER_ERROR);

    /* not Global: own profile, whatever globalProfile holds */
    const char *modes[] = { "", MODE_L, "<key>uiMode</key><string>both</string>",
        "<key>uiMode</key><string>Global</string>", "<key>uiMode</key><string/>", "<key>uiMode</key><true/>",
        "<key>uiMode</key><integer>1</integer>",
        "<key>uiMode</key><dict><key>global</key><string>global</string></dict>" };
    for (size_t i = 0; i < sizeof modes / sizeof *modes; i++) {
        char extra[1024];
        snprintf(extra, sizeof extra, "%s" SHARED, modes[i]);
        apply_is(apply_file(extra), GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, modes[i]);
        snprintf(extra, sizeof extra, "%s" SHARED_KEY "<string>x</string>", modes[i]);
        apply_is(apply_file(extra), GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, modes[i]);
    }
    apply_is(apply_file(MODE_G), GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, "global, no shared");

    struct { const char *label, *value; } bad[] = {
        { "not a dict", SHARED_KEY "<string>iPhone15,4</string>" },
        { "boolean", SHARED_KEY "<false/>" },
        { "empty dict", SHARED_KEY "<dict/>" },
        { "machine missing", SHARED_DICT(S_OS("17.2")) },
        { "osVersion missing", SHARED_DICT(S_MACHINE("iPhone15,4")) },
        { "machine integer", SHARED_DICT("<key>machine</key><integer>15</integer>" S_OS("17.2")) },
        { "osVersion real", SHARED_DICT(S_MACHINE("iPhone15,4") "<key>osVersion</key><real>17.2</real>") },
        { "machine dict", SHARED_DICT("<key>machine</key><dict/>" S_OS("17.2")) },
        { "unknown machine", SHARED_DICT(S_MACHINE("iPhone99,9") S_OS("17.2")) },
        { "OS above range", SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("19.0")) },
        { "OS below device", SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("16.5")) },
        { "OS not a version", SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("17.x")) },
        { "long machine", SHARED_DICT(S_MACHINE("iPhone15,4aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") S_OS("17.2")) },
        /* 36 chars: would read as 17.2 if the length were not bounded */
        { "long osVersion", SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("17.000000000000000000000000000000002")) },
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        char extra[1024];
        snprintf(extra, sizeof extra, MODE_G "%s", bad[i].value);
        p = apply_file(extra);
        apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_ERROR, NULL, bad[i].label);
        apply_is(p, GL_PROVIDER_NONE, GL_PROVIDER_NONE, NULL, bad[i].label);
    }

    /* through the fail-closed resolver, as the tweak uses it */
    Routed r = { { GL_PROVIDER_OK, own_p, 0 }, apply_file(MODE_G SHARED) };
    GLProvider prov = { &r, routed_resolve };
    GLProfile out;
    CHECK(gl_resolve_checked(&prov, &out) == GL_USE_PROFILE && memcmp(&out, &shared_p, sizeof out) == 0);
    r.path = apply_file(MODE_G SHARED_KEY "<dict/>");
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));
    r.path = apply_file(MODE_G SHARED);
    r.fake.result = GL_PROVIDER_ERROR;
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));
    r.fake.result = GL_PROVIDER_NONE;
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));
    CHECK(r.fake.calls == 4);
    unlink(path_of("apply.plist"));

    /* writers keep globalProfile */
    p = apply_file(SHARED);
    CFDictionaryRef a = load(p);
    CHECK(set_entry(p, "com.b", "c2") == GL_STORE_HIT && gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    CHECK(clear_entry(p, "com.b", "c2") == GL_STORE_HIT && clear_entry(p, "com.a", "c1") == GL_STORE_HIT);
    CFDictionaryRef b = load(p);
    CFStringRef k = CFStringCreateWithCString(kCFAllocatorDefault, "globalProfile", kCFStringEncodingUTF8);
    CHECK(a && b && CFDictionaryGetValue(b, k) && CFEqual(CFDictionaryGetValue(a, k), CFDictionaryGetValue(b, k)));
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &shared_p, "after writes");
    CFRelease(k);
    if (a) CFRelease(a);
    if (b) CFRelease(b);
    unlink(p);

    /* file missing or unusable */
    apply_ignores(path_of("absent.plist"), "missing");
    apply_ignores(NULL, "NULL path");
    ignored_bytes("\x00\xff\x13garbage<<", 12, "garbage");
    ignored_bytes("", 0, "empty");
    ignored_text(HEAD "<dict>" V1 ONE_ENTRY MODE_G SHARED, "truncated");
    ignored_text(ROOT("<key>version</key><integer>2</integer>" ONE_ENTRY MODE_G SHARED), "version 2");
    ignored_text(ROOT(ONE_ENTRY MODE_G SHARED), "version missing");
    ignored_text(ROOT(V1 MODE_G SHARED), "entries missing");

    static char big[GL_STORE_MAX_BYTES + 2];
    static const char valid[] = ROOT(V1 ONE_ENTRY MODE_G SHARED);
    memset(big, ' ', sizeof big);
    memcpy(big, valid, strlen(valid));
    ignored_bytes(big, GL_STORE_MAX_BYTES + 1, "oversize");

    const char *target = path_of("target.plist"), *link = path_of("link.plist");
    put_text(target, valid);
    CHECK(symlink(target, link) == 0);
    apply_ignores(link, "symlink");
    unlink(link);
    unlink(target);

    const char *d = path_of("adir");
    CHECK(mkdir(d, 0700) == 0);
    apply_ignores(d, "directory");
    CHECK(rmdir(d) == 0);

    const char *f = path_of("fifo");
    CHECK(mkfifo(f, 0600) == 0);
    alarm(5); /* a blocking open would hang */
    apply_ignores(f, "fifo");
    alarm(0);
    unlink(f);

    if (geteuid() == 0) {
        puts("NOTE: running as root, chmod 000 apply-mode case SKIPPED");
    } else {
        const char *l = path_of("locked.plist");
        static Snap before;
        put_text(l, valid);
        snap(l, &before);
        CHECK(chmod(l, 0) == 0);
        apply_ignores(l, "chmod 000");
        CHECK(chmod(l, 0600) == 0 && same_bytes(l, &before));
        unlink(l);
    }
}

/* ---- GLCtlGlobal.h: the `--global` commands ---- */

#define BAD_FILE "error=tuple_or_store_file_invalid\n"
#define FOUND_SHARED "found=yes\nmachine=iPhone15,4\nmarketing=iPhone 15\nmodel=D37AP\nos_version=17.2.1\n"

/* Runs one command and compares the exit code and both streams exactly. argv always holds
 * four usable strings, so a wrong argc is the only thing wrong in the usage cases. */
static void ctl_is(const char *path, const char *cmd, int argc, const char *a0, const char *a1,
                   int want_rc, const char *want_out, const char *want_err, const char *label) {
    char *argv[] = { (char *)a0, (char *)a1, "extra", "extra", NULL };
    char *o = NULL, *e = NULL;
    size_t on = 0, en = 0;
    FILE *out = open_memstream(&o, &on), *err = open_memstream(&e, &en);
    if (!out || !err) { puts("setup: open_memstream"); exit(2); }
    int rc = gl_ctl_global(cmd, argc, argv, path, out, err);
    fclose(out);
    fclose(err);
    CHECKM(rc == want_rc, label);
    CHECKM(strcmp(o, want_out) == 0, label);
    CHECKM(strcmp(e, want_err) == 0, label);
    free(o);
    free(e);
}
static void ctl_set(const char *p, const char *machine, const char *os, int rc, const char *out,
                    const char *err, const char *label) {
    ctl_is(p, "set", 2, machine, os, rc, out, err, label);
}
static void ctl_set_ok(const char *p, const char *label) {
    ctl_set(p, "iPhone15,4", "17.2.1", 0, "result=set\n", "", label);
}
static void ctl_get(const char *p, int rc, const char *out, const char *err, const char *label) {
    ctl_is(p, "get", 0, "", "", rc, out, err, label);
}
static void ctl_clear(const char *p, int rc, const char *out, const char *err, const char *label) {
    ctl_is(p, "clear", 0, "", "", rc, out, err, label);
}

/* Bytes and inode as before: nothing was written (a save renames a new file into place). */
static ino_t inode_of(const char *p) { struct stat st; return lstat(p, &st) == 0 ? st.st_ino : 0; }

static void read_global_is(const char *p, GLStoreResult want, const char *label) {
    GLProfile got = own_p;
    CHECKM(gl_root_read_global(p, &got) == want, label);
    CHECKM(want == GL_STORE_HIT ? memcmp(&got, &shared_p, sizeof got) == 0 : zeroed(&got), label);
}

/* set, get and clear all refuse the path; set and clear report errnum (0: none). */
static void ctl_refuses(const char *p, int rc, int errnum, const char *label) {
    char werr[64], rerr[64];
    snprintf(rerr, sizeof rerr, "%s", rc == GL_CTL_REFUSED ? BAD_FILE : "error=store_io\n");
    if (errnum) snprintf(werr, sizeof werr, "error=store_io errno=%d\n", errnum);
    else snprintf(werr, sizeof werr, "%s", rerr);
    ctl_set(p, "iPhone15,4", "17.2.1", rc, "", werr, label);
    ctl_clear(p, rc, "", werr, label);
    ctl_get(p, rc, "", rerr, label);
    read_global_is(p, rc == GL_CTL_REFUSED ? GL_STORE_INVALID : GL_STORE_UNREADABLE, label);
    CHECKM(no_tmp(), label);
}
static void ctl_refuses_bytes(const void *bytes, size_t n, const char *label) {
    const char *p = path_of("ctlbad.plist");
    static Snap before;
    put(p, bytes, n);
    snap(p, &before);
    ino_t ino = inode_of(p);
    ctl_refuses(p, GL_CTL_REFUSED, 0, label);
    CHECKM(same_bytes(p, &before) && inode_of(p) == ino, label);
    unlink(p);
}

static void test_ctl_global_commands(void) {
    const char *p = path_of("ctl.plist");
    static Snap before;

    /* missing file: get and clear create nothing, set creates it */
    ctl_get(p, 0, "found=no\n", "", "get, no file");
    ctl_clear(p, 0, "result=absent\n", "", "clear, no file");
    read_global_is(p, GL_STORE_MISS, "read, no file");
    CHECK(!exists(p));
    ctl_set_ok(p, "set, no file");
    CHECK(stored_mode(p, NULL) && entry_is(p, 0, NULL, NULL, NULL));
    ctl_get(p, 0, FOUND_SHARED, "", "get after set");
    read_global_is(p, GL_STORE_HIT, "read after set");
    CHECK(gl_root_read_global(p, NULL) == GL_STORE_BAD_ARG);
    unlink(p);

    /* existing file: mode, entries and unknown keys survive set, replace and clear */
    static const char xml[] = HEAD "<dict>" V1 ONE_ENTRY MODE_G KEEP "</dict>" TAIL;
    put_text(p, xml);
    ctl_get(p, 0, "found=no\n", "", "get, no key");
    read_global_is(p, GL_STORE_MISS, "read, no key");
    snap(p, &before);
    ino_t ino = inode_of(p);
    ctl_clear(p, 0, "result=absent\n", "", "clear, no key");
    CHECK(same_bytes(p, &before) && inode_of(p) == ino);
    ctl_set_ok(p, "set, existing file");
    CHECK(stored_mode(p, "global") && entry_is(p, 1, "com.a|c1", MACHINE, OS) && extras_kept(p, xml));
    ctl_set(p, "iPhone10,3", "15.4", 0, "result=set\n", "", "replace");
    ctl_get(p, 0, "found=yes\nmachine=iPhone10,3\nmarketing=iPhone X\nmodel=D22AP\nos_version=15.4.0\n", "",
            "get after replace");
    CHECK(stored_mode(p, "global") && entry_is(p, 1, "com.a|c1", MACHINE, OS) && extras_kept(p, xml));

    /* per-container and mode writers keep globalProfile */
    CHECK(set_entry(p, "com.b", "c2") == GL_STORE_HIT && clear_entry(p, "com.a", "c1") == GL_STORE_HIT);
    CHECK(gl_root_write_mode(p, "local", NULL) == GL_STORE_HIT);
    ctl_get(p, 0, "found=yes\nmachine=iPhone10,3\nmarketing=iPhone X\nmodel=D22AP\nos_version=15.4.0\n", "",
            "get after other writers");
    ctl_clear(p, 0, "result=cleared\n", "", "clear");
    CHECK(stored_mode(p, "local") && entry_is(p, 1, "com.b|c2", MACHINE, OS) && extras_kept(p, xml));
    ctl_get(p, 0, "found=no\n", "", "get after clear");
    CHECK(no_tmp());
    unlink(p);

    /* a malformed stored value: get refuses, set replaces it, clear removes it */
    const char *bad[] = {
        SHARED_KEY "<string>iPhone15,4</string>", SHARED_KEY "<false/>", SHARED_KEY "<dict/>",
        SHARED_DICT(S_MACHINE("iPhone15,4")), SHARED_DICT(S_MACHINE("iPhone99,9") S_OS("17.2")),
        SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("16.5")),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        p = apply_file(bad[i]);
        snap(p, &before);
        ctl_get(p, GL_CTL_REFUSED, "", BAD_FILE, bad[i]);
        read_global_is(p, GL_STORE_INVALID, bad[i]);
        CHECKM(same_bytes(p, &before), bad[i]);
        ctl_set_ok(p, bad[i]);
        ctl_get(p, 0, FOUND_SHARED, "", bad[i]);
        p = apply_file(bad[i]);
        ctl_clear(p, 0, "result=cleared\n", "", bad[i]);
        ctl_get(p, 0, "found=no\n", "", bad[i]);
        CHECKM(entry_is(p, 1, "com.a|c1", MACHINE, OS), bad[i]);
    }
    unlink(p);
}

static void test_ctl_invalid_input(void) {
    static Snap before;
    const char *p = path_of("tuple.plist");
    struct { const char *label, *machine, *os; } bad[] = {
        { "unknown machine", "iPhone99,9", "17.2" },
        { "OS above range", "iPhone15,4", "19.0" },
        { "OS below range", "iPhone10,3", "14.8" },
        { "OS below device", "iPhone15,4", "16.5" },
        { "empty machine", "", "17.2" },
        { "empty OS", "iPhone15,4", "" },
        { "long machine", "iPhone15,4aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "17.2" },
        { "long OS", "iPhone15,4", "17.000000000000000000000000000000002" },
        { "not a version", "iPhone15,4", "17.x" },
        { "negative", "iPhone15,4", "17.-1" },
    };
    for (int pass = 0; pass < 2; pass++) { /* 0: no file, 1: existing file with a shared profile */
        for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
            ino_t ino = inode_of(p);
            ctl_set(p, bad[i].machine, bad[i].os, GL_CTL_REFUSED, "", BAD_FILE, bad[i].label);
            CHECKM(pass ? same_bytes(p, &before) && inode_of(p) == ino : !exists(p), bad[i].label);
        }
        CHECK(gl_root_write_global(p, MACHINE, NULL, NULL) == GL_STORE_INVALID);

        /* wrong argument counts and unknown commands: usage, nothing printed or written */
        struct { const char *cmd; int argc; } usage[] = {
            { "set", 3 }, { "set", 1 }, { "set", 0 }, { "set", 4 }, { "get", 1 }, { "get", 2 },
            { "clear", 1 }, { "clear", 2 }, { "list", 0 }, { "probe", 0 },
        };
        for (size_t i = 0; i < sizeof usage / sizeof *usage; i++) {
            ino_t ino = inode_of(p);
            ctl_is(p, usage[i].cmd, usage[i].argc, "iPhone15,4", "17.2.1", GL_CTL_USAGE, "", "", usage[i].cmd);
            CHECKM(pass ? same_bytes(p, &before) && inode_of(p) == ino : !exists(p), usage[i].cmd);
        }
        if (!pass) {
            put_text(p, ROOT(V1 ONE_ENTRY MODE_G SHARED));
            snap(p, &before);
        }
    }
    unlink(p);

    char *g[] = { "--global", NULL }, *id[] = { "com.a", "--global", NULL };
    CHECK(gl_ctl_is_global("set", 1, g) && gl_ctl_is_global("get", 1, g) && gl_ctl_is_global("clear", 1, g));
    CHECK(!gl_ctl_is_global("list", 1, g) && !gl_ctl_is_global("probe", 1, g));
    CHECK(!gl_ctl_is_global("set", 2, id) && !gl_ctl_is_global("set", 0, g + 1));
}

static void test_ctl_bad_files(void) {
    ctl_refuses_bytes("\x00\xff\x13garbage<<", 12, "garbage");
    ctl_refuses_bytes("", 0, "empty");
    static const char v2[] = ROOT("<key>version</key><integer>2</integer>" ONE_ENTRY SHARED);
    ctl_refuses_bytes(v2, strlen(v2), "version 2");

    static char big[GL_STORE_MAX_BYTES + 2];
    static const char valid[] = ROOT(V1 ONE_ENTRY MODE_G SHARED);
    memset(big, ' ', sizeof big);
    memcpy(big, valid, strlen(valid));
    ctl_refuses_bytes(big, GL_STORE_MAX_BYTES + 1, "oversize");

    /* a set that would pass the size limit */
    static char full[GL_STORE_MAX_BYTES + 1];
    static Snap before;
    const char *p = path_of("ctlfull.plist");
    int n = snprintf(full, sizeof full, HEAD "<dict>" V1 ONE_ENTRY "<key>pad</key><string>");
    size_t tail = strlen("</string></dict>" TAIL);
    memset(full + n, 'x', sizeof full - 1 - (size_t)n - tail);
    strcpy(full + sizeof full - 1 - tail, "</string></dict>" TAIL);
    put_text(p, full);
    snap(p, &before);
    ino_t ino = inode_of(p);
    ctl_set(p, "iPhone15,4", "17.2.1", GL_CTL_REFUSED, "", BAD_FILE, "too large");
    CHECK(same_bytes(p, &before) && inode_of(p) == ino && no_tmp());
    unlink(p);

    const char *target = path_of("target.plist"), *link = path_of("link.plist");
    put_text(target, valid);
    snap(target, &before);
    ino = inode_of(target);
    CHECK(symlink(target, link) == 0);
    ctl_refuses(link, GL_CTL_RUNTIME, ELOOP, "symlink");
    struct stat st;
    CHECK(lstat(link, &st) == 0 && S_ISLNK(st.st_mode));
    CHECK(same_bytes(target, &before) && inode_of(target) == ino);
    unlink(link);
    unlink(target);

    const char *d = path_of("adir");
    CHECK(mkdir(d, 0700) == 0);
    ctl_refuses(d, GL_CTL_REFUSED, 0, "directory");
    CHECK(rmdir(d) == 0); /* still empty */

    const char *f = path_of("fifo");
    CHECK(mkfifo(f, 0600) == 0);
    alarm(5); /* a blocking open would hang */
    ctl_refuses(f, GL_CTL_REFUSED, 0, "fifo");
    alarm(0);
    CHECK(lstat(f, &st) == 0 && S_ISFIFO(st.st_mode));
    unlink(f);

    if (geteuid() == 0) {
        puts("NOTE: running as root, chmod 000 --global case SKIPPED");
    } else {
        const char *l = path_of("locked.plist");
        put_text(l, valid);
        snap(l, &before);
        ino = inode_of(l);
        CHECK(chmod(l, 0) == 0);
        ctl_refuses(l, GL_CTL_RUNTIME, EACCES, "chmod 000");
        CHECK(chmod(l, 0600) == 0 && same_bytes(l, &before) && inode_of(l) == ino);
        unlink(l);
    }

    ctl_refuses(NULL, GL_CTL_RUNTIME, 0, "NULL path");
    const char *np = path_of("nodir/s.plist");
    char werr[64];
    snprintf(werr, sizeof werr, "error=store_io errno=%d\n", ENOENT);
    ctl_set(np, "iPhone15,4", "17.2.1", GL_CTL_RUNTIME, "", werr, "no directory");
    CHECK(!exists(path_of("nodir")));
}

/* What `set --global` and `clear --global` mean for the tweak's routing. */
static void test_ctl_routing(void) {
    const char *p = apply_file(MODE_G);
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, "before set --global");
    ctl_set_ok(p, "set for routing");
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &shared_p, "global, chosen");
    apply_is(p, GL_PROVIDER_NONE, GL_PROVIDER_NONE, NULL, "global, unchosen");
    CHECK(gl_root_write_mode(p, "local", NULL) == GL_STORE_HIT);
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, "local, chosen");
    CHECK(gl_root_write_mode(p, "global", NULL) == GL_STORE_HIT);
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &shared_p, "global again");
    ctl_clear(p, 0, "result=cleared\n", "", "clear for routing");
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, "after clear --global");
    unlink(p);
}

/* ---- GLSharedUI.h: the "Shared profile" section of Settings ---- */

#define LEN(s) (s), ((s) ? strlen(s) : 0)

static GLSharedResult ui_save(const char *path, const char *machine, const char *os) {
    return gl_shared_save(path, LEN(machine), LEN(os));
}

static void stored_is(const char *path, const char *want, const char *label) {
    char t[GL_SHARED_TEXT_LEN];
    memset(t, 'x', sizeof t);
    gl_shared_stored_text(path, t, sizeof t);
    CHECKM(strcmp(t, want) == 0, label);
}

static void draft_is(const char *path, const char *machine, const char *os, const char *label) {
    char m[GL_MACHINE_LEN], v[GL_ROOT_OSVERSION_LEN];
    memset(m, 'x', sizeof m);
    memset(v, 'x', sizeof v);
    gl_shared_draft(path, m, v);
    CHECKM(strcmp(m, machine) == 0 && strcmp(v, os) == 0, label);
}

static void reason_is(GLSharedResult r, const char *machine, const char *want) {
    char t[GL_SHARED_TEXT_LEN];
    gl_shared_reason_text(r, machine, t, sizeof t);
    CHECKM(strcmp(t, want) == 0, want);
}

static void test_shared_range(void) {
    int lo, hi;
    for (int i = 0; i < gl_device_count; i++) {
        const GLDevice *d = &gl_devices[i];
        int first = 0, last = 0;
        for (int maj = 1; maj <= 40; maj++) {
            char v[16];
            GLProfile p;
            snprintf(v, sizeof v, "%d.0", maj);
            if (gl_profile_make(d->machine, v, &p) != GL_OK) continue;
            if (!first) first = maj;
            last = maj;
        }
        CHECKM(gl_shared_os_range(d->machine, &lo, &hi) == 1 && lo == first && hi == last, d->machine);
    }
    /* literal rows: below the spoof floor, inside it, and newer than it */
    CHECK(gl_shared_os_range("iPhone10,3", &lo, &hi) && lo == 15 && hi == 16);
    CHECK(gl_shared_os_range("iPhone11,2", &lo, &hi) && lo == 15 && hi == 18);
    CHECK(gl_shared_os_range("iPhone15,4", &lo, &hi) && lo == 17 && hi == 18);
    const char *unknown[] = { NULL, "", "iPhone99,9", "iPhone15,4 " };
    for (size_t i = 0; i < sizeof unknown / sizeof *unknown; i++) {
        lo = hi = SENTINEL;
        CHECK(gl_shared_os_range(unknown[i], &lo, &hi) == 0 && lo == 0 && hi == 0);
    }
}

static void test_shared_reasons(void) {
    /* major 0: not a version */
    static const struct { const char *v; int major; } versions[] = {
        { "14.0", 14 }, { "14.8.1", 14 }, { "15", 15 }, { "15.4", 15 }, { "16.0", 16 }, { "16.5.1", 16 },
        { "17.0", 17 }, { "17.2.1", 17 }, { "18", 18 }, { "18.9999.9999", 18 }, { "19.0", 19 },
        { "", 0 }, { "17.", 0 }, { ".17", 0 }, { "17..2", 0 }, { "17,2", 0 }, { "17.2.1.0", 0 },
        { " 17.2", 0 }, { "17.2 ", 0 }, { "17 .2", 0 }, { "17.x", 0 }, { "-17.2", 0 }, { "+17", 0 },
        { "17.10000", 0 }, { "iOS 17", 0 }, { "\xd9\xa1\xd9\xa7", 0 }, { "\xef\xbc\x91\xef\xbc\x97", 0 },
        { "17.\xff", 0 }, { "17.000000000000000000000000000000002", 0 },
    };
    for (int i = 0; i < gl_device_count; i++) {
        const GLDevice *d = &gl_devices[i];
        for (size_t j = 0; j < sizeof versions / sizeof *versions; j++) {
            int maj = versions[j].major;
            GLSharedResult want = !maj ? GL_SHARED_BAD_FORMAT
                : (maj >= GL_SPOOF_OS_MIN && maj <= GL_SPOOF_OS_MAX && maj >= d->min_ios_major &&
                   maj <= d->max_ios_major) ? GL_SHARED_OK : GL_SHARED_BAD_RANGE;
            GLSharedResult got = gl_shared_check(LEN(d->machine), LEN(versions[j].v));
            GLProfile p;
            CHECKM(got == want, versions[j].v);
            CHECKM((got == GL_SHARED_OK) == (gl_profile_make(d->machine, versions[j].v, &p) == GL_OK),
                   versions[j].v);
        }
    }
    const char *nodevice[] = { NULL, "", "iPhone99,9", "iPhone 15", "iPhone15,4aaaaaaaaaaaaaaaaaaaaaaaaaaaa" };
    for (size_t i = 0; i < sizeof nodevice / sizeof *nodevice; i++) {
        CHECK(gl_shared_check(LEN(nodevice[i]), LEN("17.2")) == GL_SHARED_NO_DEVICE);
        CHECK(gl_shared_check(LEN(nodevice[i]), LEN("x")) == GL_SHARED_NO_DEVICE);
    }
    CHECK(gl_shared_check(LEN("iPhone15,4"), NULL, 0) == GL_SHARED_BAD_FORMAT);
    /* a NUL inside the text, or a length that does not fit, is never cut into a valid value */
    CHECK(gl_shared_check(LEN("iPhone15,4"), "17.2\0x", 6) == GL_SHARED_BAD_FORMAT);
    CHECK(gl_shared_check("iPhone15,4\0x", 12, LEN("17.2")) == GL_SHARED_NO_DEVICE);
    const char *longest = "17.0000000000000000000000000000"; /* 31 chars, the most accepted */
    CHECK(strlen(longest) == 31 && gl_shared_check(LEN("iPhone15,4"), LEN(longest)) == GL_SHARED_OK);
    CHECK(gl_shared_check(LEN("iPhone15,4"), LEN("17.00000000000000000000000000000")) == GL_SHARED_BAD_FORMAT);

    reason_is(GL_SHARED_NO_DEVICE, "", "Choose a device.");
    reason_is(GL_SHARED_BAD_FORMAT, "iPhone15,4", "Enter the iOS version as numbers, like 17.2.1.");
    reason_is(GL_SHARED_BAD_RANGE, "iPhone15,4",
              "That version is not available for iPhone 15. Allowed: iOS 17 to 18.");
    reason_is(GL_SHARED_BAD_RANGE, "iPhone10,3",
              "That version is not available for iPhone X. Allowed: iOS 15 to 16.");
    reason_is(GL_SHARED_BAD_RANGE, NULL, "That profile is not valid.");
    reason_is(GL_SHARED_FILE_ERROR, NULL, "The Ghostlify settings file could not be read or written.");
}

static void test_shared_store(void) {
    static Snap before;
    const char *p = path_of("ui.plist");
    char t[GL_SHARED_TEXT_LEN];

    /* missing file: nothing is created by reading, removing or a rejected save */
    stored_is(p, "None", "no file");
    draft_is(p, "", "", "no file");
    CHECK(gl_shared_remove(p) == GL_SHARED_OK && !exists(p));
    CHECK(ui_save(p, "", "17.2") == GL_SHARED_NO_DEVICE && !exists(p));
    CHECK(ui_save(p, "iPhone15,4", "16.5") == GL_SHARED_BAD_RANGE && !exists(p));

    CHECK(ui_save(p, "iPhone15,4", "17.2.1") == GL_SHARED_OK);
    CHECK(stored_mode(p, NULL) && entry_is(p, 0, NULL, NULL, NULL));
    stored_is(p, "iPhone 15, iOS 17.2.1", "saved, new file");
    draft_is(p, "iPhone15,4", "17.2.1", "saved, new file");
    gl_shared_saved_text(p, t, sizeof t);
    CHECK(!strcmp(t, "iPhone 15, iOS 17.2.1. Mode is Local: this applies only when Mode is Global."));
    unlink(p);

    /* existing file: mode, entries and unknown keys survive save, replace and remove */
    static const char xml[] = HEAD "<dict>" V1 ONE_ENTRY MODE_G KEEP "</dict>" TAIL;
    put_text(p, xml);
    stored_is(p, "None", "no key");
    draft_is(p, "", "", "no key");
    snap(p, &before);
    ino_t ino = inode_of(p);
    CHECK(gl_shared_remove(p) == GL_SHARED_OK && same_bytes(p, &before) && inode_of(p) == ino);
    CHECK(ui_save(p, "iPhone15,4", "17.2.1") == GL_SHARED_OK);
    CHECK(stored_mode(p, "global") && entry_is(p, 1, "com.a|c1", MACHINE, OS) && extras_kept(p, xml));
    gl_shared_saved_text(p, t, sizeof t);
    CHECK(!strcmp(t, "iPhone 15, iOS 17.2.1. A change applies the next time an app opens."));

    /* what Settings saved is what `get --global` prints and what the tweak applies */
    ctl_get(p, 0, FOUND_SHARED, "", "get after Settings save");
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &shared_p, "Settings save, chosen");
    apply_is(p, GL_PROVIDER_NONE, GL_PROVIDER_NONE, NULL, "Settings save, unchosen");
    apply_is(p, GL_PROVIDER_ERROR, GL_PROVIDER_ERROR, NULL, "Settings save, error");

    CHECK(ui_save(p, "iPhone10,3", "15.0") == GL_SHARED_OK);
    stored_is(p, "iPhone X, iOS 15.0", "replaced");
    draft_is(p, "iPhone10,3", "15.0", "replaced");
    CHECK(stored_mode(p, "global") && entry_is(p, 1, "com.a|c1", MACHINE, OS) && extras_kept(p, xml));

    /* rejected saves leave bytes and inode alone */
    struct { const char *m, *v; GLSharedResult want; } bad[] = {
        { "", "17.2", GL_SHARED_NO_DEVICE }, { "iPhone99,9", "17.2", GL_SHARED_NO_DEVICE },
        { "iPhone15,4", "", GL_SHARED_BAD_FORMAT }, { "iPhone15,4", "17,2", GL_SHARED_BAD_FORMAT },
        { "iPhone15,4", "17.000000000000000000000000000000002", GL_SHARED_BAD_FORMAT },
        { "iPhone15,4", "19.0", GL_SHARED_BAD_RANGE }, { "iPhone10,3", "17.0", GL_SHARED_BAD_RANGE },
    };
    snap(p, &before);
    ino = inode_of(p);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        CHECKM(ui_save(p, bad[i].m, bad[i].v) == bad[i].want, bad[i].v);
        CHECKM(same_bytes(p, &before) && inode_of(p) == ino, bad[i].v);
    }

    CHECK(gl_shared_remove(p) == GL_SHARED_OK);
    stored_is(p, "None", "removed");
    CHECK(stored_mode(p, "global") && entry_is(p, 1, "com.a|c1", MACHINE, OS) && extras_kept(p, xml));
    apply_is(p, GL_PROVIDER_OK, GL_PROVIDER_OK, &own_p, "after Settings remove");
    CHECK(no_tmp());
    unlink(p);

    /* a malformed stored value is never shown; save replaces it, remove clears it */
    const char *malformed[] = {
        SHARED_KEY "<string>iPhone15,4</string>", SHARED_KEY "<dict/>",
        SHARED_DICT(S_MACHINE("iPhone99,9") S_OS("17.2")), SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("16.5")),
        SHARED_DICT(S_MACHINE("iPhone15,4") S_OS("17.000000000000000000000000000000002")),
    };
    for (size_t i = 0; i < sizeof malformed / sizeof *malformed; i++) {
        p = apply_file(malformed[i]);
        snap(p, &before);
        stored_is(p, "Invalid", malformed[i]);
        draft_is(p, "", "", malformed[i]);
        CHECKM(same_bytes(p, &before), malformed[i]);
        CHECKM(ui_save(p, "iPhone15,4", "17.2.1") == GL_SHARED_OK, malformed[i]);
        stored_is(p, "iPhone 15, iOS 17.2.1", malformed[i]);
        p = apply_file(malformed[i]);
        CHECKM(gl_shared_remove(p) == GL_SHARED_OK, malformed[i]);
        stored_is(p, "None", malformed[i]);
        CHECKM(entry_is(p, 1, "com.a|c1", MACHINE, OS), malformed[i]);
    }
    unlink(p);
}

/* Save and remove fail on p and report a file error; the row shows `row`. */
static void shared_refuses(const char *p, const char *row, const char *label) {
    CHECKM(ui_save(p, "iPhone15,4", "17.2.1") == GL_SHARED_FILE_ERROR, label);
    CHECKM(gl_shared_remove(p) == GL_SHARED_FILE_ERROR, label);
    stored_is(p, row, label);
    draft_is(p, "", "", label);
    CHECKM(no_tmp(), label);
}

static void test_shared_bad_files(void) {
    static Snap before;
    static const char valid[] = ROOT(V1 ONE_ENTRY MODE_G SHARED);
    static const char *const bytes[] = {
        "garbage<<", "", ROOT("<key>version</key><integer>2</integer>" ONE_ENTRY SHARED),
    };
    const char *p = path_of("uibad.plist");
    for (size_t i = 0; i < sizeof bytes / sizeof *bytes; i++) {
        put_text(p, bytes[i]);
        snap(p, &before);
        ino_t ino = inode_of(p);
        shared_refuses(p, "Invalid", "invalid file");
        CHECK(same_bytes(p, &before) && inode_of(p) == ino);
    }
    unlink(p);

    const char *target = path_of("target.plist"), *link = path_of("link.plist");
    put_text(target, valid);
    snap(target, &before);
    CHECK(symlink(target, link) == 0);
    shared_refuses(link, "Cannot read", "symlink");
    CHECK(same_bytes(target, &before));
    unlink(link);
    unlink(target);

    shared_refuses(NULL, "Cannot read", "NULL path");
    const char *np = path_of("nodir/s.plist");
    CHECK(ui_save(np, "iPhone15,4", "17.2.1") == GL_SHARED_FILE_ERROR && !exists(path_of("nodir")));

    if (geteuid() == 0) {
        puts("NOTE: running as root, chmod 000 shared-profile case SKIPPED");
    } else {
        const char *l = path_of("locked.plist");
        put_text(l, valid);
        snap(l, &before);
        ino_t ino = inode_of(l);
        CHECK(chmod(l, 0) == 0);
        shared_refuses(l, "Cannot read", "chmod 000");
        CHECK(chmod(l, 0600) == 0 && same_bytes(l, &before) && inode_of(l) == ino);
        unlink(l);
    }
}

static void test_root(void) {
    snprintf(dir, sizeof dir, "%s/glstore.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    if (!mkdtemp(dir)) { puts("mkdtemp failed"); exit(2); }
    CHECK(strcmp(GL_STORE_UIMODE_KEY, "uiMode") == 0 && strcmp(GL_STORE_UIMODE_LOCAL, "local") == 0 &&
          strcmp(GL_STORE_UIMODE_GLOBAL, "global") == 0);
    test_mode_read();
    test_mode_write();
    test_preserve("global");
    test_preserve("local");
    test_no_mode_and_extras();
    test_refusals();
    test_grow_past_limit();
    test_bad_args_and_perms();
    test_apply_mode();
    test_ctl_global_commands(); /* after test_apply_mode: uses own_p and shared_p */
    test_ctl_invalid_input();
    test_ctl_bad_files();
    test_ctl_routing();
    test_shared_range();
    test_shared_reasons();
    test_shared_store(); /* uses own_p and shared_p */
    test_shared_bad_files();
    CHECK(gls_live == 0);   /* stand-in: every Create has a matching Release */
    CHECK(gls_misuse == 0); /* no over-release, use after release or immutable mutation */
    CHECK(rmdir(dir) == 0); /* nothing left behind */
}

int main(void) {
    char out[GL_STORE_KEY_MAX], b[GL_STORE_ID_MAX + 8], c[GL_STORE_ID_MAX + 8];

    (void)zeroed; /* check.h helper unused here */
    CHECK(GL_STORE_SCHEMA_VERSION == 1);
    CHECK(GL_STORE_MAX_BYTES == 65536);

    /* id charset: exhaustive over all byte values 1..255 as single-char ids, plus 0 as empty */
    CHECK(gl_store_id_valid("") == 0);
    CHECK(gl_store_id_valid(NULL) == 0);
    for (int ch = 1; ch < 256; ch++) {
        char s[2] = { (char)ch, '\0' };
        CHECK(gl_store_id_valid(s) == allowed(ch));
        /* same char embedded mid-id */
        char t[4] = { 'a', (char)ch, 'b', '\0' };
        CHECK(gl_store_id_valid(t) == allowed(ch));
    }

    /* length matrix 0,1,128,129 */
    fill_id(b, 0);   CHECK(gl_store_id_valid(b) == 0);
    fill_id(b, 1);   CHECK(gl_store_id_valid(b) == 1);
    fill_id(b, 127); CHECK(gl_store_id_valid(b) == 1);
    fill_id(b, 128); CHECK(gl_store_id_valid(b) == 1);
    fill_id(b, 129); CHECK(gl_store_id_valid(b) == 0);
    fill_id(b, 130); CHECK(gl_store_id_valid(b) == 0);

    /* exact built string */
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("com.apple.Maps", "ctr-1_A.b", out, sizeof out) == GL_OK);
    CHECK(strcmp(out, "com.apple.Maps|ctr-1_A.b") == 0);
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("a", "b", out, sizeof out) == GL_OK);
    CHECK(strcmp(out, "a|b") == 0);

    /* max-length ids fit GL_STORE_KEY_MAX exactly */
    fill_id(b, 128); fill_id(c, 128);
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key(b, c, out, GL_STORE_KEY_MAX) == GL_OK);
    CHECK(strlen(out) == 257 && out[128] == '|' && out[0] == 'a' && out[256] == 'a');
    /* one byte short of max: refused, zeroed */
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key(b, c, out, GL_STORE_KEY_MAX - 1) == GL_ERR_STRING);
    CHECK(all_zero(out, GL_STORE_KEY_MAX - 1) && (unsigned char)out[GL_STORE_KEY_MAX - 1] == 0xAB);

    /* length failures on either side */
    fill_id(b, 129);
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key(b, "c", out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("c", b, out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("", "c", out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("c", "", out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));

    /* every forbidden character, in either position, via key builder */
    for (int ch = 1; ch < 256; ch++) {
        if (allowed(ch)) continue;
        char bad[4] = { 'x', (char)ch, 'y', '\0' };
        memset(out, 0xAB, sizeof out);
        CHECK(gl_store_key(bad, "ok", out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
        memset(out, 0xAB, sizeof out);
        CHECK(gl_store_key("ok", bad, out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
    }
    /* named cases */
    const char *named[] = { "a|b", "a/b", "a b", "a\tb", "a\nb", "a\x7f", "caf\xc3\xa9", "..\\x", "a:b", "a=b", "a\"b", NULL };
    for (int i = 0; named[i]; i++) {
        memset(out, 0xAB, sizeof out);
        CHECK(gl_store_key(named[i], "ok", out, sizeof out) == GL_ERR_STRING && all_zero(out, sizeof out));
    }
    /* embedded NUL truncates at the C-string boundary: "a\0|b" is just "a" */
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("a\0|b", "c", out, sizeof out) == GL_OK && strcmp(out, "a|c") == 0);

    /* NULL handling */
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key(NULL, "c", out, sizeof out) == GL_ERR_NULL && all_zero(out, sizeof out));
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("c", NULL, out, sizeof out) == GL_ERR_NULL && all_zero(out, sizeof out));
    CHECK(gl_store_key("a", "b", NULL, 10) == GL_ERR_NULL);
    CHECK(gl_store_key("a", "b", out, 0) == GL_ERR_NULL);

    /* tiny output buffers: need strlen+1 */
    for (size_t n = 1; n < 4; n++) {
        memset(out, 0xAB, sizeof out);
        CHECK(gl_store_key("a", "b", out, n) == GL_ERR_STRING);
        CHECK(all_zero(out, n) && (unsigned char)out[n] == 0xAB);
    }
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("a", "b", out, 4) == GL_OK && strcmp(out, "a|b") == 0);

    /* a '|' in an id can never alias two different pairs */
    memset(out, 0xAB, sizeof out);
    CHECK(gl_store_key("a|b", "c", out, sizeof out) == GL_ERR_STRING);

    test_root();

    TEST_DONE();
}
