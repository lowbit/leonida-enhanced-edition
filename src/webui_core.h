/* Web settings UI: the pure parts (HTTP request parse, JSON, settings.txt line rewrite). No PS5 includes, so
   tests/test_webui_core.c checks them on the host. webui_server.h (payload only) does the sockets. */
#ifndef WEBUI_CORE_H
#define WEBUI_CORE_H
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define WEBUI_REQ_MAX 8192   /* request line + headers + body */

struct wu_req {
    char method[8];
    char path[128];
    char host[128];
    char origin[160];
    long clen;             /* Content-Length, -1 when absent */
    const char *body;      /* points into the request buffer */
    size_t blen;
};

static int wu_lc(int c) { return c >= 'A' && c <= 'Z' ? c | 0x20 : c; }
static int wu_hdr_is(const char *l, size_t n, const char *name) {
    size_t k = strlen(name);
    if (n <= k || l[k] != ':') return 0;
    for (size_t i = 0; i < k; i++) if (wu_lc((unsigned char)l[i]) != wu_lc((unsigned char)name[i])) return 0;
    return 1;
}
static void wu_hdr_val(const char *l, size_t n, size_t k, char *dst, size_t cap) {
    const char *v = l + k + 1, *e = l + n;
    while (v < e && (*v == ' ' || *v == '\t')) v++;
    while (e > v && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r')) e--;
    size_t m = (size_t)(e - v); if (m >= cap) m = cap - 1;
    memcpy(dst, v, m); dst[m] = 0;
}

/* Header end in buf[0..n): offset just past "\r\n\r\n", or 0 when not there yet. */
static size_t wu_hdr_end(const char *buf, size_t n) {
    for (size_t i = 3; i < n; i++)
        if (buf[i] == '\n' && buf[i - 1] == '\r' && buf[i - 2] == '\n' && buf[i - 3] == '\r') return i + 1;
    return 0;
}

/* Parse a complete request in buf[0..n). Returns 0 = ok, 1 = need more bytes, -1 = malformed. */
static int wu_parse(const char *buf, size_t n, struct wu_req *r) {
    memset(r, 0, sizeof *r); r->clen = -1;
    size_t he = wu_hdr_end(buf, n);
    if (!he) return n >= WEBUI_REQ_MAX ? -1 : 1;
    const char *p = buf, *le = memchr(p, '\n', he);
    if (!le) return -1;
    const char *sp = memchr(p, ' ', (size_t)(le - p));
    if (!sp || sp == p || (size_t)(sp - p) >= sizeof r->method) return -1;
    memcpy(r->method, p, (size_t)(sp - p));
    const char *u = sp + 1, *sp2 = memchr(u, ' ', (size_t)(le - u));
    if (!sp2 || sp2 == u || *u != '/') return -1;
    size_t ul = (size_t)(sp2 - u);
    const char *q = memchr(u, '?', ul); if (q) ul = (size_t)(q - u);
    if (ul >= sizeof r->path) return -1;
    memcpy(r->path, u, ul);
    for (p = le + 1; p < buf + he; ) {
        le = memchr(p, '\n', (size_t)(buf + he - p));
        if (!le) break;
        size_t ln = (size_t)(le - p);
        if (wu_hdr_is(p, ln, "Host")) wu_hdr_val(p, ln, 4, r->host, sizeof r->host);
        else if (wu_hdr_is(p, ln, "Origin")) wu_hdr_val(p, ln, 6, r->origin, sizeof r->origin);
        else if (wu_hdr_is(p, ln, "Content-Length")) {
            char v[24]; wu_hdr_val(p, ln, 14, v, sizeof v);
            long c = 0; const char *d = v;
            if (!*d) return -1;
            for (; *d; d++) { if (*d < '0' || *d > '9' || c > WEBUI_REQ_MAX) return -1; c = c * 10 + (*d - '0'); }
            r->clen = c;
        }
        p = le + 1;
    }
    size_t want = r->clen > 0 ? (size_t)r->clen : 0;
    if (he + want > WEBUI_REQ_MAX) return -1;
    if (n < he + want) return 1;
    r->body = buf + he; r->blen = want;
    return 0;
}

/* Cross-origin check: no Origin header (curl, same-origin GET) is fine; otherwise its host[:port] must equal Host. */
static int wu_same_origin(const struct wu_req *r) {
    if (!r->origin[0]) return 1;
    const char *o = strstr(r->origin, "://");
    if (!o || !r->host[0]) return 0;
    o += 3;
    size_t ol = strlen(o); if (ol && o[ol - 1] == '/') ol--;
    if (ol != strlen(r->host)) return 0;
    for (size_t i = 0; i < ol; i++) if (wu_lc((unsigned char)o[i]) != wu_lc((unsigned char)r->host[i])) return 0;
    return 1;
}

/* Append s JSON-escaped (no quotes) to out at *o; truncates safely. */
static void wu_json_str(char *out, size_t cap, size_t *o, const char *s) {
    for (; *s && *o + 7 < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { out[(*o)++] = '\\'; out[(*o)++] = (char)c; }
        else if (c < 0x20) *o += (size_t)snprintf(out + *o, cap - *o, "\\u%04x", c);
        else out[(*o)++] = (char)c;
    }
    out[*o < cap ? *o : cap - 1] = 0;
}
static void wu_put(char *out, size_t cap, size_t *o, const char *s) {
    size_t l = strlen(s);
    if (*o + l >= cap) l = *o + 1 < cap ? cap - *o - 1 : 0;
    memcpy(out + *o, s, l); *o += l; out[*o] = 0;
}

/* 1 when name is in list[0..n) (case-insensitive, like settings.txt names): may be changed while the game runs */
static int wu_is_live(const char *name, const char *const *list, unsigned n) {
    for (unsigned i = 0; i < n; i++) {
        const char *a = name, *b = list[i];
        while (*a && *b && wu_lc((unsigned char)*a) == wu_lc((unsigned char)*b)) a++, b++;
        if (!*a && !*b) return 1;
    }
    return 0;
}

/* {"version":"..","settings":[{"name":"..","value":0|1,"live":bool},..]} -> length, or -1 if cap was too small.
   live may be NULL (all false). */
static int wu_settings_json(char *out, size_t cap, const char *version, const char *const *names, const int *vals,
                            const int *live, int n) {
    size_t o = 0; char num[40];
    if (cap < 2) return -1;
    out[0] = 0;
    wu_put(out, cap, &o, "{\"version\":\""); wu_json_str(out, cap, &o, version);
    wu_put(out, cap, &o, "\",\"settings\":[");
    for (int i = 0; i < n; i++) {
        wu_put(out, cap, &o, i ? ",{\"name\":\"" : "{\"name\":\""); wu_json_str(out, cap, &o, names[i]);
        snprintf(num, sizeof num, "\",\"value\":%d,\"live\":%s}", vals[i] ? 1 : 0, live && live[i] ? "true" : "false");
        wu_put(out, cap, &o, num);
    }
    wu_put(out, cap, &o, "]}");
    return o + 1 >= cap ? -1 : (int)o;
}

/* GET /api/status body -> length, or -1 if cap was too small */
static int wu_status_json(char *out, size_t cap, const char *version, int running, int shortcut, const char *ip, int port) {
    size_t o = 0; char num[64];
    if (cap < 2) return -1;
    out[0] = 0;
    wu_put(out, cap, &o, "{\"version\":\""); wu_json_str(out, cap, &o, version);
    snprintf(num, sizeof num, "\",\"game_running\":%s,\"shortcut\":%s,\"ip\":\"", running ? "true" : "false",
             shortcut ? "true" : "false");
    wu_put(out, cap, &o, num); wu_json_str(out, cap, &o, ip ? ip : "");
    snprintf(num, sizeof num, "\",\"port\":%d}", port); wu_put(out, cap, &o, num);
    return o + 1 >= cap ? -1 : (int)o;
}

/* Body {"action":"install"|"remove"} -> 1 install, 2 remove, -1 bad */
static int wu_parse_action(const char *b, size_t n) {
    char tmp[256]; if (n >= sizeof tmp) return -1;
    memcpy(tmp, b, n); tmp[n] = 0;
    const char *p = strstr(tmp, "\"action\"");
    if (!p) return -1;
    p += 8; while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != ':') return -1;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (!strncmp(p, "\"install\"", 9)) return 1;
    if (!strncmp(p, "\"remove\"", 8)) return 2;
    return -1;
}

/* Read the value of "name=v" in a settings.txt text (case-insensitive name, spaces around it allowed, # comments
   skipped). Returns 0/1, or -1 when the line is not there. */
static int wu_cfg_get(const char *txt, const char *name) {
    size_t nl = strlen(name);
    for (const char *l = txt; l && *l; ) {
        const char *e = strchr(l, '\n'), *k = l;
        while (*k == ' ' || *k == '\t') k++;
        if (*k != '#') {
            size_t i = 0;
            while (i < nl && k[i] && wu_lc((unsigned char)k[i]) == wu_lc((unsigned char)name[i])) i++;
            if (i == nl) {
                const char *q = k + nl; while (*q == ' ' || *q == '\t') q++;
                if (*q == '=') { q++; while (*q == ' ' || *q == '\t') q++; return *q && *q != '0' && *q != '\n' && *q != '\r'; }
            }
        }
        l = e ? e + 1 : NULL;
    }
    return -1;
}

/* Rewrite in[] into out[cap] with the line "name=<val>" set (all other lines copied byte for byte; the line is
   appended when missing; # comment lines never match). Returns the new length or -1 when out is too small. */
static long wu_kv_rewrite(const char *in, size_t n, const char *name, const char *val, char *out, size_t cap) {
    size_t o = 0, nl = strlen(name); int found = 0; char line[160];
    int ll = snprintf(line, sizeof line, "%s=%s\n", name, val);
    if (ll < 0 || (size_t)ll >= sizeof line) return -1;
    for (size_t i = 0; i < n; ) {
        const char *l = in + i, *e = memchr(l, '\n', n - i);
        size_t len = e ? (size_t)(e - l) + 1 : n - i;
        const char *k = l, *end = l + len;
        while (k < end && (*k == ' ' || *k == '\t')) k++;
        int match = 0;
        if (!found && k < end && *k != '#' && (size_t)(end - k) > nl) {
            size_t j = 0;
            while (j < nl && wu_lc((unsigned char)k[j]) == wu_lc((unsigned char)name[j])) j++;
            if (j == nl) { const char *q = k + nl; while (q < end && (*q == ' ' || *q == '\t')) q++; match = q < end && *q == '='; }
        }
        const char *src = match ? line : l; size_t sl = match ? (size_t)ll : len;
        if (match) found = 1;
        if (o + sl > cap) return -1;
        memcpy(out + o, src, sl); o += sl; i += len;
    }
    if (!found) {
        if (o && out[o - 1] != '\n') { if (o + 1 > cap) return -1; out[o++] = '\n'; }
        if (o + (size_t)ll > cap) return -1;
        memcpy(out + o, line, (size_t)ll); o += (size_t)ll;
    }
    return (long)o;
}
static long wu_cfg_rewrite(const char *in, size_t n, const char *name, int v, char *out, size_t cap) {
    return wu_kv_rewrite(in, n, name, v ? "1" : "0", out, cap);
}

/* Offline Store text limits (vipatch.c ST_LINES / ST_LINE) */
#define WU_ST_LINES 8
#define WU_ST_LINE  120
/* Body {"store":"<text>"} (JSON string: \n \r \t \" \\ \/ \uXXXX -> UTF-8).
   Returns 2 store (text in out, \r dropped, NUL-terminated), -1 bad body, -2 store text too long
   (more than WU_ST_LINES lines or a line over WU_ST_LINE bytes). */
static int wu_parse_files(const char *b, size_t n, char *out, size_t cap) {
    char tmp[4096]; if (n >= sizeof tmp || cap < 2) return -1;
    memcpy(tmp, b, n); tmp[n] = 0;
    const char *p;
    if (!(p = strstr(tmp, "\"store\""))) return -1;
    p += 7; while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != ':') return -1;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != '"') return -1;
    size_t o = 0; int lines = 1, ll = 0;
    for (; *p && *p != '"'; p++) {
        unsigned c = (unsigned char)*p; char u[4]; int un = 1;
        if (c == '\\') {
            c = (unsigned char)*++p;
            if (c == 'n') c = '\n'; else if (c == 'r') c = '\r'; else if (c == 't') c = ' ';
            else if (c == 'u') {
                unsigned x = 0;
                for (int i = 0; i < 4; i++) { char h = *++p; x <<= 4;
                    if (h >= '0' && h <= '9') x |= (unsigned)(h - '0'); else if (h >= 'a' && h <= 'f') x |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') x |= (unsigned)(h - 'A' + 10); else return -1; }
                if (x >= 0xD800 && x < 0xE000) return -1;           /* surrogates (emoji): not in the game font */
                if (x < 0x80) c = x;
                else if (x < 0x800) { u[0] = (char)(0xC0 | x >> 6); u[1] = (char)(0x80 | (x & 63)); un = 2; }
                else { u[0] = (char)(0xE0 | x >> 12); u[1] = (char)(0x80 | ((x >> 6) & 63)); u[2] = (char)(0x80 | (x & 63)); un = 3; }
            } else if (c != '"' && c != '\\' && c != '/') return -1;
        } else if (c < 0x20) return -1;
        if (un == 1) u[0] = (char)c;
        if (un == 1 && c == '\r') continue;
        if (un == 1 && c == '\n') { if (++lines > WU_ST_LINES) return -2; ll = 0; }
        else if ((ll += un) > WU_ST_LINE) return -2;
        if (o + (size_t)un + 1 >= cap) return -2;
        memcpy(out + o, u, (size_t)un); o += (size_t)un;
    }
    if (*p != '"') return -1;
    while (o && (out[o - 1] == '\n' || out[o - 1] == ' ')) o--;    /* trailing empty lines */
    out[o] = 0;
    return 2;
}

/* Body {"name":"...","value":0|1} -> name (unescaped, \" and \\ only) and value. 0 = ok, -1 = bad. */
static int wu_parse_set(const char *b, size_t n, char *name, size_t cap, int *val) {
    char tmp[512]; if (n >= sizeof tmp) return -1;
    memcpy(tmp, b, n); tmp[n] = 0;
    const char *p = strstr(tmp, "\"name\"");
    if (!p) return -1;
    p += 6; while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != ':') return -1;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p++ != '"') return -1;
    size_t o = 0;
    for (; *p && *p != '"'; p++) {
        char c = *p;
        if (c == '\\') { c = *++p; if (c != '"' && c != '\\' && c != '/') return -1; }
        if ((unsigned char)c < 0x20 || o + 1 >= cap) return -1;
        name[o++] = c;
    }
    if (*p != '"' || !o) return -1;
    name[o] = 0;
    const char *v = strstr(p + 1, "\"value\"");
    if (!v) v = strstr(tmp, "\"value\"");           /* value before name */
    if (!v) return -1;
    v += 7; while (*v == ' ' || *v == '\t' || *v == '\n' || *v == '\r') v++;
    if (*v++ != ':') return -1;
    while (*v == ' ' || *v == '\t' || *v == '\n' || *v == '\r') v++;
    if (*v == '0' || !strncmp(v, "false", 5)) *val = 0;
    else if (*v == '1' || !strncmp(v, "true", 4)) *val = 1;
    else return -1;
    char t = v[0] == '0' || v[0] == '1' ? v[1] : v[0] == 'f' ? v[5] : v[4];
    if (t != ',' && t != '}' && t != ' ' && t != '\n' && t != '\r' && t != '\t') return -1;
    return 0;
}
#endif
