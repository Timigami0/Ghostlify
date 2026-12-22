#include "check.h"
#include "GLProvider.h"

static GLPassthrough run(GLFakeProvider *f, GLProfile *out) {
    GLProvider prov = gl_fake_provider(f);
    memset(out, 0xAB, sizeof *out);
    return gl_resolve_checked(&prov, out);
}

int main(void) {
    GLProfile good, out;
    CHECK(gl_profile_make("iPhone14,2", "16.7.15", &good) == GL_OK);
    GLFakeProvider f;

    /* Crane absent / libSandy missing: provider reports NONE */
    memset(&f, 0, sizeof f); f.result = GL_PROVIDER_NONE; f.profile = good;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    /* XPC error / libSandy denied: provider reports ERROR */
    f.result = GL_PROVIDER_ERROR;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));

    /* malformed profiles even though provider says OK */
    f.result = GL_PROVIDER_OK;
    GLProfile m;
    memset(&m, 0, sizeof m); f.profile = m;           /* all empty */
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; m.machine[0] = '\0'; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; m.marketing[0] = '\0'; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; m.model[0] = '\0'; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; memset(m.marketing, 'A', sizeof m.marketing); f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; memset(m.machine, 'A', sizeof m.machine); f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; memset(m.model, 'A', sizeof m.model); f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    int bad_os[] = { 0, 99, -1, 14, 19 };
    for (size_t i = 0; i < sizeof bad_os / sizeof bad_os[0]; i++) {
        m = good; m.os_major = bad_os[i]; f.profile = m;
        CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    }
    m = good; m.os_minor = 1000000; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; m.os_patch = 2147483647; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));
    m = good; m.os_minor = -2147483647 - 1; f.profile = m;
    CHECK(run(&f, &out) == GL_PASSTHROUGH && zeroed(&out));

    /* sanity: untouched good profile still passes */
    f.profile = good;
    CHECK(run(&f, &out) == GL_USE_PROFILE && memcmp(&out, &good, sizeof out) == 0);

    /* NULL provider / NULL out */
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(NULL, &out) == GL_PASSTHROUGH && zeroed(&out));
    GLProvider noresolve = { &f, NULL };
    memset(&out, 0xAB, sizeof out);
    CHECK(gl_resolve_checked(&noresolve, &out) == GL_PASSTHROUGH && zeroed(&out));
    GLProvider prov = gl_fake_provider(&f);
    f.calls = 0;
    CHECK(gl_resolve_checked(&prov, NULL) == GL_PASSTHROUGH);
    CHECK(f.calls == 0);
    CHECK(gl_resolve_checked(NULL, NULL) == GL_PASSTHROUGH);
    TEST_DONE();
}
