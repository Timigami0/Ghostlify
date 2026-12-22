#include "check.h"
#include "GLRouter.h"

#define CANARY 0x5A

static const int versions[][3] = {
    {15, 0, 0}, {15, 7, 9}, {16, 0, 0}, {16, 7, 15}, {17, 2, 1}, {18, 0, 0}, {18, 10, 3}
};
#define NV ((int)(sizeof versions / sizeof versions[0]))

static int make(const GLDevice *d, const int *v, GLProfile *p) {
    char s[32];
    if (v[2]) snprintf(s, sizeof s, "%d.%d.%d", v[0], v[1], v[2]);
    else snprintf(s, sizeof s, "%d.%d", v[0], v[1]);
    return gl_profile_make(d->machine, s, p) == GL_OK;
}

static void test_all_rows(void) {
    for (int i = 0; i < gl_device_count; i++) {
        for (int k = 0; k < NV; k++) {
            const GLDevice *d = &gl_devices[i];
            const int *v = versions[k];
            if (v[0] < d->min_ios_major || v[0] > d->max_ios_major) continue;
            GLProfile p;
            if (!make(d, v, &p)) { CHECK(0 && "profile make"); continue; }
            char exp[32], buf[64];
            if (v[2]) snprintf(exp, sizeof exp, "%d.%d.%d", v[0], v[1], v[2]);
            else snprintf(exp, sizeof exp, "%d.%d", v[0], v[1]);

            CHECK(gl_router_mg_string(&p, "ProductType", buf, sizeof buf) == GL_ROUTE_OK);
            CHECK(strcmp(buf, d->machine) == 0);
            CHECK(gl_router_mg_string(&p, "HWModelStr", buf, sizeof buf) == GL_ROUTE_OK);
            CHECK(strcmp(buf, d->model) == 0);
            CHECK(gl_router_mg_string(&p, "ProductVersion", buf, sizeof buf) == GL_ROUTE_OK);
            CHECK(strcmp(buf, exp) == 0);

            size_t n = sizeof buf;
            CHECK(gl_router_sysctl(&p, "hw.machine", buf, &n) == GL_ROUTE_OK);
            CHECK(strcmp(buf, d->machine) == 0 && n == strlen(d->machine) + 1);
            n = sizeof buf;
            CHECK(gl_router_sysctl(&p, "hw.model", buf, &n) == GL_ROUTE_OK);
            CHECK(strcmp(buf, d->model) == 0 && n == strlen(d->model) + 1);
            n = sizeof buf;
            CHECK(gl_router_sysctl(&p, "kern.osproductversion", buf, &n) == GL_ROUTE_OK);
            CHECK(strcmp(buf, exp) == 0 && n == strlen(exp) + 1);

            char m[256];
            memset(m, 'x', sizeof m);
            gl_router_uname_machine(&p, m);
            CHECK(strcmp(m, d->machine) == 0);
        }
    }
}

static void test_pass(void) {
    GLProfile p; char buf[64]; size_t n = sizeof buf;
    CHECK(gl_profile_make("iPhone14,2", "16.7.1", &p) == GL_OK);
    CHECK(gl_router_mg_string(&p, "SerialNumber", buf, sizeof buf) == GL_ROUTE_PASS);
    CHECK(gl_router_mg_string(&p, "", buf, sizeof buf) == GL_ROUTE_PASS);
    CHECK(gl_router_mg_string(&p, "productType", buf, sizeof buf) == GL_ROUTE_PASS); /* case sensitive */
    CHECK(gl_router_sysctl(&p, "kern.osversion", buf, &n) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(&p, "kern.osrelease", buf, &n) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(&p, "hw.memsize", buf, &n) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(&p, "", buf, &n) == GL_ROUTE_PASS);
    CHECK(n == sizeof buf); /* untouched on PASS */

    /* NULL args */
    CHECK(gl_router_mg_string(NULL, "ProductType", buf, sizeof buf) == GL_ROUTE_PASS);
    CHECK(gl_router_mg_string(&p, NULL, buf, sizeof buf) == GL_ROUTE_PASS);
    CHECK(gl_router_mg_string(&p, "ProductType", NULL, sizeof buf) == GL_ROUTE_PASS);
    CHECK(gl_router_mg_string(&p, "ProductType", buf, 0) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(NULL, "hw.machine", buf, &n) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(&p, NULL, buf, &n) == GL_ROUTE_PASS);
    CHECK(gl_router_sysctl(&p, "hw.machine", buf, NULL) == GL_ROUTE_PASS);
    gl_router_uname_machine(NULL, buf);
    gl_router_uname_machine(&p, NULL);
    CHECK(gl_router_os_at_least(NULL, 15, 0, 0) == 0);
    CHECK(gl_format_version(NULL, buf, sizeof buf) == -1);
    CHECK(gl_format_version(&p, NULL, sizeof buf) == -1);
    CHECK(gl_format_version(&p, buf, 0) == -1);

    /* MG buffer too small: pass (original answers) and buffer not written */
    memset(buf, CANARY, sizeof buf);
    CHECK(gl_router_mg_string(&p, "ProductType", buf, 5) == GL_ROUTE_PASS);
    CHECK((unsigned char)buf[0] == CANARY);
    /* exact fit: "iPhone14,2" = 10 chars + NUL */
    CHECK(gl_router_mg_string(&p, "ProductType", buf, 11) == GL_ROUTE_OK);
    CHECK(strcmp(buf, "iPhone14,2") == 0);
    memset(buf, CANARY, sizeof buf);
    CHECK(gl_router_mg_string(&p, "ProductType", buf, 10) == GL_ROUTE_PASS);
    CHECK((unsigned char)buf[0] == CANARY);
}

static void test_sysctl_semantics(void) {
    GLProfile p;
    CHECK(gl_profile_make("iPhone14,2", "16.7.1", &p) == GL_OK); /* "iPhone14,2" needs 11 */
    unsigned char b[64];
    size_t n;

    /* size query */
    n = 999;
    CHECK(gl_router_sysctl(&p, "hw.machine", NULL, &n) == GL_ROUTE_OK && n == 11);
    n = 0;
    CHECK(gl_router_sysctl(&p, "hw.model", NULL, &n) == GL_ROUTE_OK && n == 6); /* D63AP */

    /* exact fit, canary after */
    memset(b, CANARY, sizeof b);
    n = 11;
    CHECK(gl_router_sysctl(&p, "hw.machine", b, &n) == GL_ROUTE_OK && n == 11);
    CHECK(strcmp((char *)b, "iPhone14,2") == 0);
    for (size_t i = 11; i < sizeof b; i++) CHECK(b[i] == CANARY);

    /* one byte short */
    memset(b, CANARY, sizeof b);
    n = 10;
    CHECK(gl_router_sysctl(&p, "hw.machine", b, &n) == GL_ROUTE_NOMEM && n == 11);
    for (size_t i = 0; i < sizeof b; i++) CHECK(b[i] == CANARY);

    /* zero length */
    memset(b, CANARY, sizeof b);
    n = 0;
    CHECK(gl_router_sysctl(&p, "hw.machine", b, &n) == GL_ROUTE_NOMEM && n == 11);
    for (size_t i = 0; i < sizeof b; i++) CHECK(b[i] == CANARY);

    /* large buffer: *oldlenp shrinks to written length, rest untouched */
    memset(b, CANARY, sizeof b);
    n = sizeof b;
    CHECK(gl_router_sysctl(&p, "hw.machine", b, &n) == GL_ROUTE_OK && n == 11);
    CHECK(strcmp((char *)b, "iPhone14,2") == 0);
    for (size_t i = 11; i < sizeof b; i++) CHECK(b[i] == CANARY);

    /* version string: "16.7.1" needs 7; one short -> NOMEM */
    memset(b, CANARY, sizeof b);
    n = 6;
    CHECK(gl_router_sysctl(&p, "kern.osproductversion", b, &n) == GL_ROUTE_NOMEM && n == 7);
    for (size_t i = 0; i < sizeof b; i++) CHECK(b[i] == CANARY);
    n = 7;
    CHECK(gl_router_sysctl(&p, "kern.osproductversion", b, &n) == GL_ROUTE_OK && n == 7);
    CHECK(strcmp((char *)b, "16.7.1") == 0);
}

static void test_format_and_compare(void) {
    GLProfile p; char buf[32];
    CHECK(gl_profile_make("iPhone14,2", "16.0", &p) == GL_OK);
    CHECK(gl_format_version(&p, buf, sizeof buf) == 4 && strcmp(buf, "16.0") == 0);
    CHECK(gl_profile_make("iPhone14,2", "16.0.0", &p) == GL_OK);
    CHECK(gl_format_version(&p, buf, sizeof buf) == 4 && strcmp(buf, "16.0") == 0); /* patch 0 omitted */
    CHECK(gl_profile_make("iPhone14,2", "16.0.1", &p) == GL_OK);
    CHECK(gl_format_version(&p, buf, sizeof buf) == 6 && strcmp(buf, "16.0.1") == 0);
    CHECK(gl_profile_make("iPhone14,2", "16.7.15", &p) == GL_OK);
    CHECK(gl_format_version(&p, buf, sizeof buf) == 7 && strcmp(buf, "16.7.15") == 0);
    CHECK(gl_format_version(&p, buf, 7) == -1);  /* needs 8 with NUL */
    CHECK(gl_format_version(&p, buf, 8) == 7);
    CHECK(gl_format_version(&p, buf, 1) == -1 && buf[0] == '\0');

    /* os_at_least boundaries on 16.7.15 */
    CHECK(gl_router_os_at_least(&p, 16, 7, 15) == 1);  /* equal */
    CHECK(gl_router_os_at_least(&p, 16, 7, 16) == 0);  /* patch above */
    CHECK(gl_router_os_at_least(&p, 16, 7, 14) == 1);
    CHECK(gl_router_os_at_least(&p, 16, 8, 0) == 0);   /* minor above, patch below */
    CHECK(gl_router_os_at_least(&p, 16, 6, 99) == 1);  /* minor below beats larger patch */
    CHECK(gl_router_os_at_least(&p, 17, 0, 0) == 0);
    CHECK(gl_router_os_at_least(&p, 15, 99, 99) == 1); /* major below beats larger minor/patch */
    CHECK(gl_router_os_at_least(&p, 0, 0, 0) == 1);
    CHECK(gl_router_os_at_least(&p, 16, 0, 0) == 1);
    CHECK(gl_router_os_at_least(&p, 17, 0, 0) == 0);
}

static void test_uname(void) {
    GLProfile p; char m[256];
    CHECK(gl_profile_make("iPhone14,2", "16.0", &p) == GL_OK);
    memset(m, 'x', sizeof m);
    gl_router_uname_machine(&p, m);
    CHECK(strcmp(m, "iPhone14,2") == 0);
    for (int i = 11; i < 256; i++) CHECK(m[i] == '\0'); /* rest cleared, terminated */

    /* unterminated machine (invalid profile, defensive): bounded, terminated */
    GLProfile bad = p;
    memset(bad.machine, 'M', sizeof bad.machine);
    memset(m, 'x', sizeof m);
    gl_router_uname_machine(&bad, m);
    CHECK(m[GL_MACHINE_LEN] == '\0' && m[255] == '\0');
    CHECK(memchr(m, '\0', 256) != NULL);
}

int main(void) {
    (void)zeroed; /* helper from check.h, unused here */
    test_all_rows();
    test_pass();
    test_sysctl_semantics();
    test_format_and_compare();
    test_uname();
    TEST_DONE();
}
