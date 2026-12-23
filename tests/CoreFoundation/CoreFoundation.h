#ifndef GL_TEST_COREFOUNDATION_STANDIN_H
#define GL_TEST_COREFOUNDATION_STANDIN_H

/*
 * TEST STAND-IN, NOT APPLE'S CODE. A small header-only imitation of the few CoreFoundation
 * calls used by src/GLStoreRoot.h and its host test, so they build with plain cc on Linux.
 * Found through -Itests; device builds use the SDK's CoreFoundation and never see this file.
 *
 * Plist support is an XML subset: dict, key, string, integer, real, true, false (no array,
 * date, data, comment, CDATA, binary or OpenStep format). Anything else is rejected.
 *
 * Reference counting is modelled for the test: released objects are kept and marked dead,
 * so gls_live (objects still referenced) and gls_misuse (over-release, use after release,
 * mutation of an immutable dictionary) can be asserted. CFSTR constants are not counted.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef long CFIndex;
typedef unsigned long CFTypeID;
typedef unsigned char Boolean;
typedef unsigned char UInt8;

enum { GLS_DICT = 1, GLS_STRING, GLS_NUMBER, GLS_BOOL, GLS_DATA };

typedef struct gls_obj {
    int type, constant, mutable_;
    long rc;
    char *bytes;              /* string (NUL terminated) or data */
    size_t len;
    long long i;              /* integer or boolean */
    double d;
    int is_float;
    struct gls_obj **keys, **vals;
    size_t count, cap;
    struct gls_obj *next;     /* keeps dead objects reachable */
} gls_obj;

typedef const void *CFTypeRef;
typedef const void *CFAllocatorRef;
typedef const void *CFPropertyListRef;
typedef const void *CFErrorRef;
typedef const gls_obj *CFStringRef;
typedef const gls_obj *CFDataRef;
typedef const gls_obj *CFNumberRef;
typedef const gls_obj *CFDictionaryRef;
typedef gls_obj *CFMutableDictionaryRef;

static const int kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;
#define kCFAllocatorDefault NULL
enum { kCFStringEncodingUTF8 = 0x08000100 };
enum { kCFNumberIntType = 9, kCFNumberLongLongType = 11 };
enum { kCFPropertyListImmutable = 0 };
enum { kCFPropertyListXMLFormat_v1_0 = 100 };

static long gls_live, gls_misuse;
static gls_obj *gls_all;

static inline void *gls_xalloc(void *p, size_t n) {
    void *q = realloc(p, n ? n : 1);
    if (!q) { puts("stand-in: out of memory"); exit(2); }
    return q;
}

static inline gls_obj *gls_new(int type) {
    gls_obj *o = gls_xalloc(NULL, sizeof *o);
    memset(o, 0, sizeof *o);
    o->type = type;
    o->rc = 1;
    o->next = gls_all;
    gls_all = o;
    gls_live++;
    return o;
}

static inline gls_obj *gls_use(const void *p) {
    gls_obj *o = (gls_obj *)p;
    if (o->rc <= 0) gls_misuse++;
    return o;
}

static inline void gls_retain(gls_obj *o) { if (!o->constant) o->rc++; }

static inline void CFRelease(CFTypeRef p) {
    gls_obj *o = (gls_obj *)p;
    if (!o) { gls_misuse++; return; } /* Apple's CFRelease(NULL) crashes */
    if (o->constant) return;
    if (o->rc <= 0) { gls_misuse++; return; }
    if (--o->rc > 0) return;
    gls_live--;
    for (size_t i = 0; i < o->count; i++) { CFRelease(o->keys[i]); CFRelease(o->vals[i]); }
    free(o->keys); free(o->vals); free(o->bytes);
    o->keys = o->vals = NULL;
    o->bytes = NULL;
    o->count = o->cap = o->len = 0;
}

static inline CFTypeID CFGetTypeID(CFTypeRef p) { return (CFTypeID)gls_use(p)->type; }
static inline CFTypeID CFDictionaryGetTypeID(void) { return GLS_DICT; }
static inline CFTypeID CFStringGetTypeID(void) { return GLS_STRING; }
static inline CFTypeID CFNumberGetTypeID(void) { return GLS_NUMBER; }

static inline gls_obj *gls_string(const char *s, size_t n) {
    gls_obj *o = gls_new(GLS_STRING);
    o->bytes = gls_xalloc(NULL, n + 1);
    memcpy(o->bytes, s, n);
    o->bytes[n] = '\0';
    o->len = n;
    return o;
}

static inline CFStringRef CFStringCreateWithCString(CFAllocatorRef a, const char *s, int enc) {
    (void)a; (void)enc;
    return gls_string(s, strlen(s));
}

/* Like Apple's: false unless the string and its NUL fit; the buffer is then unspecified.
 * The bytes are not checked as UTF-8 here. */
static inline Boolean CFStringGetCString(CFStringRef s, char *buf, CFIndex size, int enc) {
    const gls_obj *o = gls_use(s);
    if (enc != kCFStringEncodingUTF8 || size <= 0) return 0;
    if (o->len + 1 > (size_t)size) {
        memcpy(buf, o->bytes, (size_t)size); /* truncated, unterminated: must not be used */
        return 0;
    }
    memcpy(buf, o->bytes, o->len + 1);
    return 1;
}

/* Constant strings: interned by content, never released. */
static inline CFStringRef gls_cfstr(const char *s) {
    static gls_obj *table[32];
    for (size_t i = 0; i < 32; i++) {
        if (!table[i]) {
            table[i] = gls_string(s, strlen(s));
            table[i]->constant = 1;
            gls_live--;
            return table[i];
        }
        if (strcmp(table[i]->bytes, s) == 0) return table[i];
    }
    puts("stand-in: constant string table full");
    exit(2);
}
#define CFSTR(s) gls_cfstr(s)

static inline Boolean CFEqual(CFTypeRef pa, CFTypeRef pb) {
    const gls_obj *a = gls_use(pa), *b = gls_use(pb);
    if (a->type != b->type) return 0;
    switch (a->type) {
        case GLS_STRING:
        case GLS_DATA: return a->len == b->len && memcmp(a->bytes, b->bytes, a->len) == 0;
        case GLS_NUMBER: return a->is_float == b->is_float && (a->is_float ? a->d == b->d : a->i == b->i);
        case GLS_BOOL: return a->i == b->i;
        default:
            if (a->count != b->count) return 0;
            for (size_t i = 0; i < a->count; i++) {
                size_t j = 0;
                while (j < b->count && !CFEqual(a->keys[i], b->keys[j])) j++;
                if (j == b->count || !CFEqual(a->vals[i], b->vals[j])) return 0;
            }
            return 1;
    }
}

static inline CFNumberRef CFNumberCreate(CFAllocatorRef a, int type, const void *v) {
    (void)a;
    gls_obj *o = gls_new(GLS_NUMBER);
    o->i = type == kCFNumberIntType ? *(const int *)v : *(const long long *)v;
    return o;
}
static inline Boolean CFNumberIsFloatType(CFNumberRef n) { return (Boolean)gls_use(n)->is_float; }
static inline Boolean CFNumberGetValue(CFNumberRef n, int type, void *out) {
    const gls_obj *o = gls_use(n);
    if (type != kCFNumberLongLongType) return 0;
    *(long long *)out = o->is_float ? (long long)o->d : o->i;
    /* like Apple's: true when the conversion is lossless, so 1.0 converts */
    return (Boolean)(!o->is_float || (double)(long long)o->d == o->d);
}

static inline CFDataRef CFDataCreate(CFAllocatorRef a, const UInt8 *bytes, CFIndex n) {
    (void)a;
    gls_obj *o = gls_new(GLS_DATA);
    o->bytes = gls_xalloc(NULL, (size_t)n);
    if (n) memcpy(o->bytes, bytes, (size_t)n);
    o->len = (size_t)n;
    return o;
}
static inline const UInt8 *CFDataGetBytePtr(CFDataRef d) { return (const UInt8 *)gls_use(d)->bytes; }
static inline CFIndex CFDataGetLength(CFDataRef d) { return (CFIndex)gls_use(d)->len; }

static inline CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef a, CFIndex cap, const void *k,
                                                               const void *v) {
    (void)a; (void)cap; (void)k; (void)v;
    gls_obj *o = gls_new(GLS_DICT);
    o->mutable_ = 1;
    return o;
}

static inline size_t gls_find(const gls_obj *d, CFTypeRef key) {
    size_t i = 0;
    while (i < d->count && !CFEqual(d->keys[i], key)) i++;
    return i;
}

static inline void gls_dict_put(gls_obj *d, gls_obj *k, gls_obj *v) {
    size_t i = gls_find(d, k);
    gls_retain(v);
    if (i < d->count) { CFRelease(d->vals[i]); d->vals[i] = v; return; }
    if (d->count == d->cap) {
        d->cap = d->cap ? d->cap * 2 : 8;
        d->keys = gls_xalloc(d->keys, d->cap * sizeof *d->keys);
        d->vals = gls_xalloc(d->vals, d->cap * sizeof *d->vals);
    }
    gls_retain(k);
    d->keys[d->count] = k;
    d->vals[d->count] = v;
    d->count++;
}

static inline CFIndex CFDictionaryGetCount(CFDictionaryRef d) { return (CFIndex)gls_use(d)->count; }

static inline const void *CFDictionaryGetValue(CFDictionaryRef d, const void *key) {
    const gls_obj *o = gls_use(d);
    size_t i = gls_find(o, key);
    return i < o->count ? o->vals[i] : NULL;
}
static inline Boolean CFDictionaryContainsKey(CFDictionaryRef d, const void *key) {
    return CFDictionaryGetValue(d, key) != NULL;
}
static inline void CFDictionarySetValue(CFMutableDictionaryRef d, const void *key, const void *value) {
    if (!gls_use(d)->mutable_) { gls_misuse++; return; }
    gls_dict_put(d, gls_use(key), gls_use(value));
}
static inline void CFDictionaryRemoveValue(CFMutableDictionaryRef d, const void *key) {
    if (!gls_use(d)->mutable_) { gls_misuse++; return; }
    size_t i = gls_find(d, key);
    if (i == d->count) return;
    CFRelease(d->keys[i]);
    CFRelease(d->vals[i]);
    d->count--;
    d->keys[i] = d->keys[d->count];
    d->vals[i] = d->vals[d->count];
}
static inline CFMutableDictionaryRef CFDictionaryCreateMutableCopy(CFAllocatorRef a, CFIndex cap,
                                                                   CFDictionaryRef src) {
    CFMutableDictionaryRef o = CFDictionaryCreateMutable(a, cap, NULL, NULL);
    const gls_obj *s = gls_use(src);
    for (size_t i = 0; i < s->count; i++) gls_dict_put(o, s->keys[i], s->vals[i]);
    return o;
}

/* ---- XML plist parser ---- */
typedef struct { const char *p, *end; } gls_in;

static inline void gls_space(gls_in *in) {
    while (in->p < in->end && (*in->p == ' ' || *in->p == '\t' || *in->p == '\r' || *in->p == '\n')) in->p++;
}
static inline int gls_eat(gls_in *in, const char *lit) {
    size_t n = strlen(lit);
    if ((size_t)(in->end - in->p) < n || memcmp(in->p, lit, n) != 0) return 0;
    in->p += n;
    return 1;
}
static inline int gls_skip_past(gls_in *in, char c) {
    while (in->p < in->end) if (*in->p++ == c) return 1;
    return 0;
}

/* Text up to "</tag>", entities decoded. NULL if malformed. */
static inline gls_obj *gls_text(gls_in *in, const char *tag) {
    char *buf = gls_xalloc(NULL, (size_t)(in->end - in->p) + 1);
    size_t n = 0;
    while (in->p < in->end && *in->p != '<') {
        char c = *in->p;
        if (c == '\0') goto bad;
        if (c != '&') { buf[n++] = c; in->p++; continue; }
        if (gls_eat(in, "&amp;")) buf[n++] = '&';
        else if (gls_eat(in, "&lt;")) buf[n++] = '<';
        else if (gls_eat(in, "&gt;")) buf[n++] = '>';
        else if (gls_eat(in, "&quot;")) buf[n++] = '"';
        else if (gls_eat(in, "&apos;")) buf[n++] = '\'';
        else goto bad;
    }
    if (!gls_eat(in, "</") || !gls_eat(in, tag) || !gls_eat(in, ">")) goto bad;
    gls_obj *s = gls_string(buf, n);
    free(buf);
    return s;
bad:
    free(buf);
    return NULL;
}

static inline gls_obj *gls_value(gls_in *in, int depth) {
    gls_space(in);
    if (depth > 16) return NULL;
    if (gls_eat(in, "<true/>") || gls_eat(in, "<false/>")) {
        gls_obj *b = gls_new(GLS_BOOL);
        b->i = in->p[-4] == 'u'; /* "<true/>" ends "ue/>", "<false/>" ends "se/>" */
        return b;
    }
    if (gls_eat(in, "<string/>")) return gls_string("", 0);
    if (gls_eat(in, "<string>")) return gls_text(in, "string");
    int real = 0;
    if (gls_eat(in, "<integer>") || (real = gls_eat(in, "<real>"))) {
        gls_obj *t = gls_text(in, real ? "real" : "integer");
        if (!t) return NULL;
        char *stop = NULL;
        errno = 0;
        gls_obj *o = gls_new(GLS_NUMBER);
        o->is_float = real;
        if (real) o->d = strtod(t->bytes, &stop);
        else o->i = strtoll(t->bytes, &stop, 10);
        int ok = t->len > 0 && stop == t->bytes + t->len && errno == 0;
        CFRelease(t);
        if (!ok) { CFRelease(o); return NULL; }
        return o;
    }
    if (gls_eat(in, "<dict/>")) return gls_new(GLS_DICT);
    if (!gls_eat(in, "<dict>")) return NULL;
    gls_obj *d = gls_new(GLS_DICT);
    for (;;) {
        gls_space(in);
        if (gls_eat(in, "</dict>")) return d;
        if (!gls_eat(in, "<key>")) break;
        gls_obj *k = gls_text(in, "key");
        if (!k) break;
        gls_obj *v = gls_value(in, depth + 1);
        if (!v) { CFRelease(k); break; }
        gls_dict_put(d, k, v);
        CFRelease(k);
        CFRelease(v);
    }
    CFRelease(d);
    return NULL;
}

static inline CFPropertyListRef CFPropertyListCreateWithData(CFAllocatorRef a, CFDataRef data, int options,
                                                             void *format, CFErrorRef *error) {
    (void)a; (void)options; (void)format; (void)error;
    const gls_obj *d = gls_use(data);
    gls_in in = { d->bytes, d->bytes + d->len };
    gls_space(&in);
    if (gls_eat(&in, "<?xml") && !gls_skip_past(&in, '>')) return NULL;
    gls_space(&in);
    if (gls_eat(&in, "<!DOCTYPE") && !gls_skip_past(&in, '>')) return NULL;
    gls_space(&in);
    if (!gls_eat(&in, "<plist version=\"1.0\">")) return NULL;
    gls_obj *root = gls_value(&in, 0);
    if (!root) return NULL;
    gls_space(&in);
    int ok = gls_eat(&in, "</plist>");
    gls_space(&in);
    if (!ok || in.p != in.end) { CFRelease(root); return NULL; }
    return root;
}

/* ---- XML plist serialiser ---- */
typedef struct { char *b; size_t n, cap; } gls_out;

static inline void gls_emit(gls_out *o, const char *s) {
    size_t n = strlen(s);
    if (o->n + n + 1 > o->cap) {
        o->cap = (o->n + n + 1) * 2;
        o->b = gls_xalloc(o->b, o->cap);
    }
    memcpy(o->b + o->n, s, n + 1);
    o->n += n;
}
static inline void gls_emit_text(gls_out *o, const char *tag, const char *s) {
    gls_emit(o, "<"); gls_emit(o, tag); gls_emit(o, ">");
    for (; *s; s++) {
        char one[2] = { *s, '\0' };
        gls_emit(o, *s == '&' ? "&amp;" : *s == '<' ? "&lt;" : *s == '>' ? "&gt;" : one);
    }
    gls_emit(o, "</"); gls_emit(o, tag); gls_emit(o, ">\n");
}
static inline int gls_write_value(gls_out *o, const gls_obj *v) {
    char num[64];
    switch (v->type) {
        case GLS_STRING: gls_emit_text(o, "string", v->bytes); return 1;
        case GLS_BOOL: gls_emit(o, v->i ? "<true/>\n" : "<false/>\n"); return 1;
        case GLS_NUMBER:
            if (v->is_float) snprintf(num, sizeof num, "%.17g", v->d);
            else snprintf(num, sizeof num, "%lld", v->i);
            gls_emit_text(o, v->is_float ? "real" : "integer", num);
            return 1;
        case GLS_DICT:
            gls_emit(o, "<dict>\n");
            for (size_t i = 0; i < v->count; i++) {
                gls_emit_text(o, "key", v->keys[i]->bytes);
                if (!gls_write_value(o, v->vals[i])) return 0;
            }
            gls_emit(o, "</dict>\n");
            return 1;
        default: return 0;
    }
}
static inline CFDataRef CFPropertyListCreateData(CFAllocatorRef a, CFPropertyListRef plist, int format,
                                                 int options, CFErrorRef *error) {
    (void)format; (void)options; (void)error;
    gls_out o = { NULL, 0, 0 };
    gls_emit(&o, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                 "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                 "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                 "<plist version=\"1.0\">\n");
    CFDataRef data = NULL;
    if (gls_write_value(&o, gls_use(plist))) {
        gls_emit(&o, "</plist>\n");
        data = CFDataCreate(a, (const UInt8 *)o.b, (CFIndex)o.n);
    }
    free(o.b);
    return data;
}

#endif
