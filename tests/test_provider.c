#include "check.h"
#include "GLProvider.h"

int main(void) {
    GLProfile good, out;
    CHECK(gl_profile_make("iPhone14,2", "16.7.15", &good) == GL_OK);
    GLFakeProvider f; memset(&f, 0, sizeof f);
    GLProvider prov = gl_fake_provider(&f);
    CHECK(prov.ctx == &f && prov.resolve != NULL);

    /* raw fake: returns preset result and counts calls */
    f.result = GL_PROVIDER_OK; f.profile = good;
    GLProfile raw; memset(&raw, 0, sizeof raw);
    CHECK(prov.resolve(prov.ctx, &raw) == GL_PROVIDER_OK);
    CHECK(f.calls == 1 && memcmp(&raw, &good, sizeof raw) == 0);
    f.result = GL_PROVIDER_NONE;
    CHECK(prov.resolve(prov.ctx, &raw) == GL_PROVIDER_NONE && f.calls == 2);
    f.result = GL_PROVIDER_ERROR;
    CHECK(prov.resolve(prov.ctx, &raw) == GL_PROVIDER_ERROR && f.calls == 3);

    /* checked: exactly one resolve per call, exact copy */
    f.calls = 0; f.result = GL_PROVIDER_OK; f.profile = good;
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&prov, &out) == GL_USE_PROFILE);
    CHECK(f.calls == 1);
    CHECK(memcmp(&out, &good, sizeof out) == 0);
    CHECK(gl_resolve_checked(&prov, &out) == GL_USE_PROFILE && f.calls == 2);

    /* NONE / ERROR passthrough, out zeroed, one call each */
    GLProviderResult rs[] = { GL_PROVIDER_NONE, GL_PROVIDER_ERROR };
    for (int i = 0; i < 2; i++) {
        f.calls = 0; f.result = rs[i]; f.profile = good;
        memset(&out, 0xAB, sizeof out);
        CHECK(gl_resolve_checked(&prov, &out) == GL_PASSTHROUGH);
        CHECK(zeroed(&out));
        CHECK(f.calls == 1);
    }

    /* every device with OK result is accepted and copied exactly */
    for (int i = 0; i < gl_device_count; i++) {
        GLProfile p;
        int os = gl_devices[i].max_ios_major < 18 ? gl_devices[i].max_ios_major : 18;
        char v[16]; snprintf(v, sizeof v, "%d.0", os);
        CHECK(gl_profile_make(gl_devices[i].machine, v, &p) == GL_OK);
        f.calls = 0; f.result = GL_PROVIDER_OK; f.profile = p;
        memset(&out, 0xAB, sizeof out);
        CHECK(gl_resolve_checked(&prov, &out) == GL_USE_PROFILE);
        CHECK(memcmp(&out, &p, sizeof out) == 0 && f.calls == 1);
    }
    TEST_DONE();
}
