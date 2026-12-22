#include "check.h"
#include "GLProcess.h"

int main(void) {
    (void)zeroed; /* helper from check.h, unused here */
    const char *app = "/var/containers/Bundle/Application/X/Foo.app";
    CHECK(gl_should_inject("com.example.foo", app) == 1);
    CHECK(gl_should_inject("org.x", "/a/B.app") == 1);
    CHECK(gl_should_inject("com.applesauce.thing", app) == 1); /* prefix is "com.apple." only */
    CHECK(gl_should_inject("com.apple", app) == 1);            /* no trailing dot: not the prefix */

    /* system apps and SpringBoard */
    CHECK(gl_should_inject("com.apple.springboard", "/System/Library/CoreServices/SpringBoard.app") == 0);
    CHECK(gl_should_inject("com.apple.springboard", app) == 0);
    CHECK(gl_should_inject("com.apple.mobilesafari", app) == 0);
    CHECK(gl_should_inject("com.apple.", app) == 0);

    /* extensions, daemons, non-app paths */
    CHECK(gl_should_inject("com.example.foo", "/a/Foo.app/PlugIns/Ext.appex") == 0);
    CHECK(gl_should_inject("com.example.foo.ext", "/a/Ext.appex") == 0);
    CHECK(gl_should_inject("com.example.foo", "/usr/libexec/mydaemon") == 0);
    CHECK(gl_should_inject("com.example.foo", "/a/Foo.app/") == 0); /* trailing slash: not ".app" end */
    CHECK(gl_should_inject("com.example.foo", "/a/Foo.application") == 0);
    CHECK(gl_should_inject("com.example.foo", ".app") == 0);
    CHECK(gl_should_inject("com.example.foo", "") == 0);

    /* NULL / empty */
    CHECK(gl_should_inject(NULL, app) == 0);
    CHECK(gl_should_inject("com.example.foo", NULL) == 0);
    CHECK(gl_should_inject(NULL, NULL) == 0);
    CHECK(gl_should_inject("", app) == 0);

    /* length bound: 255 ok, 256 rejected */
    char id[512];
    memset(id, 'a', sizeof id);
    id[255] = '\0';
    CHECK(gl_should_inject(id, app) == 1);
    id[255] = 'a'; id[256] = '\0';
    CHECK(gl_should_inject(id, app) == 0);
    id[300] = '\0';
    CHECK(gl_should_inject(id, app) == 0);
    TEST_DONE();
}
