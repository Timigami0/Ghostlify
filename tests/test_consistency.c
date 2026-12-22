#include "check.h"

static const char *const k_os[] = { "15.0", "15.8.3", "16.7.15", "17.0", "18.0.1", "18.7.1" };

int main(void) {
    int accepted = 0;
    for (int i = 0; i < gl_device_count; i++) {
        const GLDevice *d = &gl_devices[i];
        for (size_t k = 0; k < sizeof k_os / sizeof k_os[0]; k++) {
            GLProfile p;
            GLStatus st = gl_profile_make(d->machine, k_os[k], &p);
            int a, b, c;
            CHECK(gl_parse_version(k_os[k], &a, &b, &c) == GL_OK);
            int allowed = a >= d->min_ios_major && a <= d->max_ios_major;
            CHECK(st == (allowed ? GL_OK : GL_ERR_OS_RANGE));
            if (st != GL_OK) { CHECK(zeroed(&p)); continue; }
            accepted++;
            /* what hw.machine / hw.model / marketing / os would report */
            CHECK(strcmp(p.machine, d->machine) == 0);
            CHECK(strcmp(p.model, d->model) == 0);
            CHECK(strcmp(p.marketing, d->marketing) == 0);
            CHECK(p.os_major == a && p.os_minor == b && p.os_patch == c);
            int dar = gl_darwin_major_for_ios(p.os_major);
            CHECK(dar >= 21 && dar <= 24);
            CHECK(dar == p.os_major + 6);
            CHECK(gl_profile_validate(&p) == GL_OK);

            /* single-field mutations */
            GLProfile m;
            m = p; strcpy(m.machine, "iPhone0,0");
            CHECK(gl_profile_validate(&m) == GL_ERR_UNKNOWN_DEVICE);
            m = p; strcpy(m.model, "ZZZAP");
            CHECK(gl_profile_validate(&m) == GL_ERR_MISMATCH);
            m = p; strcpy(m.marketing, "iPhone 99");
            CHECK(gl_profile_validate(&m) == GL_ERR_MISMATCH);
            m = p; m.os_major = d->min_ios_major - 1;
            CHECK(gl_profile_validate(&m) == GL_ERR_OS_RANGE);
            m = p; m.os_major = d->max_ios_major + 1;
            CHECK(gl_profile_validate(&m) == GL_ERR_OS_RANGE);
            m = p; m.os_major = 0;
            CHECK(gl_profile_validate(&m) == GL_ERR_OS_RANGE);
        }
    }
    CHECK(accepted > 0);
    printf("accepted tuples: %d\n", accepted);
    TEST_DONE();
}
