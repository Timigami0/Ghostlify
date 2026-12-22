#include "check.h"
#include "GLStore.h"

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

    TEST_DONE();
}
