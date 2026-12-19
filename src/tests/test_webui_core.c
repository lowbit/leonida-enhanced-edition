/* Host test of webui_core.h: cc -std=c11 -Wall -Wextra -Werror -Isrc src/tests/test_webui_core.c */
#include <stdio.h>
#include <string.h>
#include "webui_core.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static int parse(const char *s, struct wu_req *r) { return wu_parse(s, strlen(s), r); }

int main(void) {
    struct wu_req r;
    /* request parse */
    CHECK(parse("GET / HTTP/1.1\r\nHost: 10.0.0.5:1986\r\n\r\n", &r) == 0);
    CHECK(!strcmp(r.method, "GET") && !strcmp(r.path, "/") && !strcmp(r.host, "10.0.0.5:1986") && r.blen == 0);
    CHECK(parse("GET /api/settings?x=1 HTTP/1.1\r\nhost:a\r\n\r\n", &r) == 0 && !strcmp(r.path, "/api/settings"));
    CHECK(parse("GET / HTTP/1.1\r\nHost: a\r\n", &r) == 1);                       /* headers not complete */
    CHECK(parse("POST /api/settings HTTP/1.1\r\nContent-Length: 10\r\n\r\n{\"a\"", &r) == 1);
    const char *post = "POST /api/settings HTTP/1.1\r\nHost: ps5:1986\r\nOrigin: http://ps5:1986\r\n"
                       "content-length: 27\r\n\r\n{\"name\":\"60 FPS\",\"value\":1}";
    CHECK(parse(post, &r) == 0 && r.blen == 27 && !memcmp(r.body, "{\"name\":\"60 FPS\",\"value\":1}", 27));
    CHECK(parse("POST / HTTP/1.1\r\nContent-Length: 99999\r\n\r\n", &r) == -1);
    CHECK(parse("POST / HTTP/1.1\r\nContent-Length: -1\r\n\r\n", &r) == -1);
    CHECK(parse("GARBAGE\r\n\r\n", &r) == -1);
    CHECK(parse("GET nopath HTTP/1.1\r\n\r\n", &r) == -1);
    { static char big[WEBUI_REQ_MAX + 10]; memset(big, 'a', sizeof big - 1); CHECK(wu_parse(big, WEBUI_REQ_MAX, &r) == -1); }

    /* origin */
    parse(post, &r); CHECK(wu_same_origin(&r));
    parse("GET / HTTP/1.1\r\nHost: ps5:1986\r\n\r\n", &r); CHECK(wu_same_origin(&r));
    parse("POST / HTTP/1.1\r\nHost: ps5:1986\r\nOrigin: http://evil.com\r\n\r\n", &r); CHECK(!wu_same_origin(&r));
    parse("POST / HTTP/1.1\r\nHost: ps5:1986\r\nOrigin: http://ps5:19860\r\n\r\n", &r); CHECK(!wu_same_origin(&r));
    parse("POST / HTTP/1.1\r\nHost: ps5:1986\r\nOrigin: null\r\n\r\n", &r); CHECK(!wu_same_origin(&r));

    /* JSON */
    char j[512]; const char *names[] = { "60 FPS", "Q\"uo\\te", "tab\t" }; int vals[] = { 1, 0, 7 };
    int live[] = { 0, 1, 0 };
    int l = wu_settings_json(j, sizeof j, "1.1.0", names, vals, live, 3);
    CHECK(l > 0 && !strcmp(j, "{\"version\":\"1.1.0\",\"settings\":[{\"name\":\"60 FPS\",\"value\":1,\"live\":false},"
                              "{\"name\":\"Q\\\"uo\\\\te\",\"value\":0,\"live\":true},{\"name\":\"tab\\u0009\",\"value\":1,\"live\":false}]}"));
    CHECK(wu_settings_json(j, 20, "1.1.0", names, vals, live, 3) == -1);
    CHECK(wu_settings_json(j, sizeof j, "1", names, vals, NULL, 1) > 0 && strstr(j, "\"live\":false"));
    /* live list */
    { const char *lv[] = { "FOV", "Color filter" };
      CHECK(wu_is_live("fov", lv, 2) && wu_is_live("Color Filter", lv, 2));
      CHECK(!wu_is_live("FO", lv, 2) && !wu_is_live("FOVX", lv, 2) && !wu_is_live("60 FPS", lv, 2) && !wu_is_live("FOV", lv, 0)); }
    /* status */
    l = wu_status_json(j, sizeof j, "1.2.1", 1, 0, "192.168.1.5", 1986);
    CHECK(l > 0 && !strcmp(j, "{\"version\":\"1.2.1\",\"game_running\":true,\"shortcut\":false,\"ip\":\"192.168.1.5\",\"port\":1986}"));
    CHECK(wu_status_json(j, sizeof j, "1", 0, 1, NULL, 1) > 0 && strstr(j, "\"ip\":\"\""));
    CHECK(wu_status_json(j, 30, "1.2.1", 1, 0, "192.168.1.5", 1986) == -1);
    /* shortcut action */
    { const char *a1 = "{\"action\":\"install\"}", *a2 = "{ \"action\" : \"remove\" }", *a3 = "{\"action\":\"x\"}";
      CHECK(wu_parse_action(a1, strlen(a1)) == 1 && wu_parse_action(a2, strlen(a2)) == 2);
      CHECK(wu_parse_action(a3, strlen(a3)) == -1 && wu_parse_action("{}", 2) == -1 && wu_parse_action("", 0) == -1); }

    /* settings get / rewrite */
    const char *cfg = "# head 60 FPS=0\n60 FPS=0\n  120 hz = 1\nUnknown thing=1\n40 FPS=0";
    CHECK(wu_cfg_get(cfg, "60 FPS") == 0 && wu_cfg_get(cfg, "120 Hz") == 1 && wu_cfg_get(cfg, "Missing") == -1);
    CHECK(wu_cfg_get(cfg, "40 FPS") == 0 && wu_cfg_get(cfg, "60 FP") == -1);
    char out[256]; long n;
    n = wu_cfg_rewrite(cfg, strlen(cfg), "60 FPS", 1, out, sizeof out); out[n] = 0;
    CHECK(!strcmp(out, "# head 60 FPS=0\n60 FPS=1\n  120 hz = 1\nUnknown thing=1\n40 FPS=0"));
    n = wu_cfg_rewrite(cfg, strlen(cfg), "120 Hz", 0, out, sizeof out); out[n] = 0;
    CHECK(!strcmp(out, "# head 60 FPS=0\n60 FPS=0\n120 Hz=0\nUnknown thing=1\n40 FPS=0"));
    n = wu_cfg_rewrite(cfg, strlen(cfg), "40 FPS", 1, out, sizeof out); out[n] = 0;
    CHECK(!strcmp(out, "# head 60 FPS=0\n60 FPS=0\n  120 hz = 1\nUnknown thing=1\n40 FPS=1\n"));
    n = wu_cfg_rewrite(cfg, strlen(cfg), "New", 1, out, sizeof out); out[n] = 0;
    CHECK(!strcmp(out, "# head 60 FPS=0\n60 FPS=0\n  120 hz = 1\nUnknown thing=1\n40 FPS=0\nNew=1\n"));
    n = wu_cfg_rewrite("", 0, "A", 1, out, sizeof out); out[n] = 0; CHECK(!strcmp(out, "A=1\n"));
    CHECK(wu_cfg_rewrite(cfg, strlen(cfg), "60 FPS", 1, out, 10) == -1);

    /* POST body */
    char name[64]; int v = -1;
    CHECK(!wu_parse_set("{\"name\":\"60 FPS\",\"value\":1}", 27, name, sizeof name, &v) && !strcmp(name, "60 FPS") && v == 1);
    CHECK(!wu_parse_set("{ \"value\" : false , \"name\" : \"A\\\"b\" }", 36, name, sizeof name, &v) && !strcmp(name, "A\"b") && v == 0);
    CHECK(wu_parse_set("{\"name\":\"x\",\"value\":2}", 21, name, sizeof name, &v) == -1);
    CHECK(wu_parse_set("{\"name\":\"x\",\"value\":10}", 22, name, sizeof name, &v) == -1);
    CHECK(wu_parse_set("{\"name\":\"\",\"value\":1}", 20, name, sizeof name, &v) == -1);
    CHECK(wu_parse_set("{\"value\":1}", 11, name, sizeof name, &v) == -1);
    CHECK(wu_parse_set("{\"name\":\"x\"}", 12, name, sizeof name, &v) == -1);

    /* store.txt (Offline Store notice card) */
    {
        char st[1200];
        const char *b = "{\"store\":\"Line 1\\nZ\\u00fcrich \\\"q\\\"\\r\\n\"}";
        CHECK(wu_parse_files(b, strlen(b), st, sizeof st) == 2 && !strcmp(st, "Line 1\nZ\xc3\xbcrich \"q\""));
        b = "{\"store\":\"1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\"}";
        CHECK(wu_parse_files(b, strlen(b), st, sizeof st) == -2);
        char lng[300]; strcpy(lng, "{\"store\":\""); memset(lng + 10, 'a', 121); strcpy(lng + 131, "\"}");
        CHECK(wu_parse_files(lng, strlen(lng), st, sizeof st) == -2);
        CHECK(wu_parse_files("{\"store\":\"\\ud83d\\ude00\"}", 24, st, sizeof st) == -1);
        CHECK(wu_parse_files("{}", 2, st, sizeof st) == -1);
        CHECK(wu_parse_files("{\"fov\":250}", 11, st, sizeof st) == -1);   /* third person FOV is set in the game */
    }

    if (fails) { printf("%d failed\n", fails); return 1; }
    printf("test_webui_core: all passed\n");
    return 0;
}
