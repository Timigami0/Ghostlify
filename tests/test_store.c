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
