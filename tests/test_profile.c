#include "check.h"
#include "GLProvider.h"

static void test_table(void) {
    CHECK(gl_device_count == 23);
    for (int i = 0; i < gl_device_count; i++) {
        const GLDevice *d = &gl_devices[i];
        for (int j = 0; j < i; j++)
            CHECK(strcmp(d->machine, gl_devices[j].machine) != 0 &&
                  strcmp(d->model, gl_devices[j].model) != 0 &&
                  strcmp(d->marketing, gl_devices[j].marketing) != 0);
        CHECK(strlen(d->marketing) < GL_MARKETING_LEN);
        CHECK(strlen(d->machine) < GL_MACHINE_LEN);
        CHECK(strlen(d->model) < GL_MODEL_LEN);
        for (int os = 15; os <= 18; os++) {
            GLProfile p; char v[16];
            snprintf(v, sizeof v, "%d.1.2", os);
            GLStatus st = gl_profile_make(d->machine, v, &p);
            int allowed = os >= d->min_ios_major && os <= d->max_ios_major;
            CHECK(st == (allowed ? GL_OK : GL_ERR_OS_RANGE));
            if (allowed) {
                CHECK(gl_profile_validate(&p) == GL_OK);
                CHECK(strcmp(p.model, d->model) == 0);
                CHECK(gl_darwin_major_for_ios(os) > 0);
            } else CHECK(zeroed(&p));
        }
        GLProfile p; memset(&p, 0, sizeof p);
        strcpy(p.marketing, d->marketing); strcpy(p.machine, d->machine);
        strcpy(p.model, d->model);
        p.os_major = d->max_ios_major < 18 ? d->max_ios_major : 18;
        CHECK(gl_profile_validate(&p) == GL_OK);
    }
    CHECK(gl_darwin_major_for_ios(15) == 21 && gl_darwin_major_for_ios(18) == 24);
    CHECK(gl_darwin_major_for_ios(14) == -1 && gl_darwin_major_for_ios(19) == -1);
}

static void test_parser(void) {
    static const struct { const char *s; int ok, a, b, c; } t[] = {
        {"16.7.15", 1, 16, 7, 15}, {"16", 1, 16, 0, 0}, {"17.0", 1, 17, 0, 0},
        {"9999.9999.9999", 1, 9999, 9999, 9999},
        {"", 0,0,0,0}, {"16.", 0,0,0,0}, {".1", 0,0,0,0}, {"16.7.15.1", 0,0,0,0},
        {"99999", 0,0,0,0}, {"-1", 0,0,0,0}, {"+1", 0,0,0,0}, {" 16", 0,0,0,0},
        {"16 ", 0,0,0,0}, {"16..1", 0,0,0,0}, {"16.7x", 0,0,0,0}, {"a", 0,0,0,0},
        {"10000", 0,0,0,0},
    };
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        int a = -7, b = -7, c = -7;
        GLStatus st = gl_parse_version(t[i].s, &a, &b, &c);
        CHECK((st == GL_OK) == t[i].ok);
        if (t[i].ok) CHECK(a == t[i].a && b == t[i].b && c == t[i].c);
    }
    int a, b, c;
    CHECK(gl_parse_version(NULL, &a, &b, &c) == GL_ERR_NULL);
    char longs[64];
    memset(longs, '1', 40); longs[40] = '\0';
    CHECK(gl_parse_version(longs, &a, &b, &c) == GL_ERR_PARSE);
    memset(longs, '1', 31); longs[31] = '\0'; /* 31 chars still overflows range */
    CHECK(gl_parse_version(longs, &a, &b, &c) == GL_ERR_PARSE);
    /* length guard: <=31 chars accepted, >=32 rejected even if numerically valid */
    memset(longs, '0', 29); strcpy(longs + 29, "16");   /* 31 chars */
    CHECK(strlen(longs) == 31);
    CHECK(gl_parse_version(longs, &a, &b, &c) == GL_OK && a == 16 && b == 0 && c == 0);
    memset(longs, '0', 30); strcpy(longs + 30, "16");   /* 32 chars */
    CHECK(strlen(longs) == 32);
    CHECK(gl_parse_version(longs, &a, &b, &c) == GL_ERR_PARSE);
}

static void test_make_validate(void) {
    GLProfile p;
    CHECK(gl_profile_make("iPhone10,3", "17.0", &p) == GL_ERR_OS_RANGE && zeroed(&p));
    CHECK(gl_profile_make("iPhone15,4", "16.0", &p) == GL_ERR_OS_RANGE && zeroed(&p));
    CHECK(gl_profile_make("iPhone10,3", "14.8", &p) == GL_ERR_OS_RANGE && zeroed(&p));
    CHECK(gl_profile_make("iPhone10,3", "19.0", &p) == GL_ERR_OS_RANGE && zeroed(&p));
    CHECK(gl_profile_make("iPhone99,9", "16.0", &p) == GL_ERR_UNKNOWN_DEVICE && zeroed(&p));
    CHECK(gl_profile_make("iPhone10,3", "16.x", &p) == GL_ERR_PARSE && zeroed(&p));
    CHECK(gl_profile_make(NULL, "16.0", &p) == GL_ERR_NULL);
    CHECK(gl_profile_make("iPhone10,3", NULL, &p) == GL_ERR_NULL);
    CHECK(gl_profile_make("iPhone10,3", "16.0", NULL) == GL_ERR_NULL);
    CHECK(gl_profile_validate(NULL) == GL_ERR_NULL);

    /* contradictory tuples */
    CHECK(gl_profile_make("iPhone14,2", "17.1", &p) == GL_OK);
    GLProfile bad = p;
    strcpy(bad.marketing, "iPhone 15 Pro");
    CHECK(gl_profile_validate(&bad) == GL_ERR_MISMATCH);
    bad = p; strcpy(bad.model, "D83AP");
    CHECK(gl_profile_validate(&bad) == GL_ERR_MISMATCH);
    bad = p; strcpy(bad.machine, "iPhone16,1");
    CHECK(gl_profile_validate(&bad) == GL_ERR_MISMATCH);
    bad = p; strcpy(bad.machine, "iPhone0,0");
    CHECK(gl_profile_validate(&bad) == GL_ERR_UNKNOWN_DEVICE);
    bad = p; bad.os_minor = -1;
    CHECK(gl_profile_validate(&bad) == GL_ERR_OS_RANGE);
    bad = p; bad.os_patch = 10000;
    CHECK(gl_profile_validate(&bad) == GL_ERR_OS_RANGE);
    bad = p; bad.os_major = 14;
    CHECK(gl_profile_validate(&bad) == GL_ERR_OS_RANGE);
    bad = p; memset(bad.model, 'A', sizeof bad.model);
    CHECK(gl_profile_validate(&bad) == GL_ERR_STRING);
    CHECK(strcmp(gl_status_name(GL_ERR_MISMATCH), "GL_ERR_MISMATCH") == 0);
}

static void test_resolve(void) {
    GLProfile out, good;
    CHECK(gl_profile_make("iPhone14,2", "16.7.15", &good) == GL_OK);
    GLFakeProvider f; memset(&f, 0, sizeof f);
    GLProvider prov = gl_fake_provider(&f);

    f.result = GL_PROVIDER_OK; f.profile = good;
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&prov, &out) == GL_USE_PROFILE);
    CHECK(f.calls == 1 && memcmp(&out, &good, sizeof out) == 0);

    f.result = GL_PROVIDER_NONE; memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));
    f.result = GL_PROVIDER_ERROR; memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));

    f.result = GL_PROVIDER_OK; f.profile = good; strcpy(f.profile.model, "D83AP");
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH && zeroed(&out));

    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(NULL, &out) == GL_PASSTHROUGH && zeroed(&out));
    GLProvider nores = { NULL, NULL };
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&nores, &out) == GL_PASSTHROUGH && zeroed(&out));
    CHECK(gl_resolve_checked(&prov, NULL) == GL_PASSTHROUGH);
}

int main(void) {
    test_table(); test_parser(); test_make_validate(); test_resolve();
    printf("%d checks, %d failed\n", g_pass + g_fail, g_fail);
    return g_fail ? 1 : 0;
}
