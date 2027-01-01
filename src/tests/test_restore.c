/* needs: g_names */
/* Restore All and Restore Default in Leonida's tabs. The game does both by itself: a row that does not answer the field TAB_FIELD_FIXED and has
   another value than its default can be restored, and gets the default that stands in its row object (the game's functions at 0x8BAD9B0 and
   0x8BADB30 in 01.003.001, played here). That default is the game as it is without Leonida: every row 0 or off, but for the few in STAYS. */
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "colorfilter.h"
#include "patches.h"
static int hexb(const char *h, uint8_t *o, int max) {
    int n = 0; unsigned v;
    while (h[0] && h[1] && n < max && sscanf(h, "%2x", &v) == 1) { o[n++] = (uint8_t)v; h += 2; }
    return n;
}
#include "tab_base.h"
#pragma GCC diagnostic pop
#include "radio_volume.h"

#define N(a) (int)(sizeof(a) / sizeof((a)[0]))
#define LABELS 0xE806400u            /* src/port/tabrows.py */
#define FIELDS 0xE806090u
static uint8_t *g_mem;
static void *at(uint32_t rva) { return g_mem + rva; }
static uint32_t d(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint64_t q(const void *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static uint32_t joaat(const char *s) {
    uint32_t h = 0;
    for (; *s; s++) { h += (uint8_t)*s; h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; return h + (h << 15);
}
static const char *label(uint32_t hash) {
    for (uint64_t i = 0, n = q(at(LABELS)); i < n; i++) if (q((uint8_t *)at(LABELS) + 8 + 16 * i) == hash) return *(char **)(*(uint8_t **)((uint8_t *)at(LABELS) + 16 + 16 * i) + 8);
    return NULL;
}

/* a row as the game sees it: its object, and behind it the type, the default, the record its fields come from */
enum { BOOL, UINT = 6 };
static uint8_t *row(int i) { return *(uint8_t **)((uint8_t *)at(TAB_ROW_LIST) + 8 * i); }
static const uint32_t *record(const uint8_t *o) { return *(const uint32_t *const *)(o + 0x60); }
static const uint32_t *field(uint8_t *o, uint32_t number) {
    uint64_t *obj = *(uint64_t **)(o + 0x28);
    const uint32_t *(*ask)(void *, uint32_t) = *(void **)(*(uint8_t **)obj + 8);
    return ask(obj, number);
}
static uint32_t def(const uint8_t *o) { double v; memcpy(&v, o + 0x4C, 8); return o[0x44] == UINT ? (uint32_t)v : v > 1e-6 || v < -1e-6; }
static uint32_t get(const uint8_t *o) { uint8_t *v = *(uint8_t **)(o + 0x10); return o[0x44] == UINT ? d(v) : *v != 0; }
static void put(const uint8_t *o, uint32_t n) { uint8_t *v = *(uint8_t **)(o + 0x10); if (o[0x44] == UINT) memcpy(v, &n, 4); else *v = (uint8_t)n; }
static int can_be_restored(uint8_t *o) { return !field(o, d(at(TAB_FIELD_FIXED))) && get(o) != def(o); }
static void restore(uint8_t *o) { if (!field(o, d(at(TAB_FIELD_FIXED)))) put(o, def(o)); }

/* what is not 0 or off after Restore All: Leonida's own rows, which change nothing in the game (the tabs need the first one), and numbers that
   change nothing: 100 % is the game's own distance, Radio Volume and the gyro rows wait for Custom Radio and Gyro Aim, which are off then */
static const struct { const char *key, *group; uint32_t v; } STAYS[] = {
    { "vip_hidden_settings", "Unlock hidden settings", 1 }, { "vip_messages", "On / off messages", 1 }, { "vip_update_check", "Update check", 1 },
    { "vip_camera_distance", NULL, 100 }, { "vip_vehicle_camera_distance", NULL, 100 },   /* settings.txt has 0 for it */
    { "vip_radio_vol", NULL, RADVOL_DEF },
    { "vip_gyro_tp", NULL, 1 }, { "vip_gyro_fp", NULL, 1 }, { "vip_gyro_sens", NULL, 10 }, { "vip_gyro_sens_y", NULL, 10 },
};
/* what a new settings.txt has on and the game does not have: off after Restore All */
static const struct { const char *name, *group; } GAMES_OWN[] = { { "Frame Rate", "60 FPS" }, { "120 Hz", "120 Hz" }, { "Weather Fix", "Weather fix" },
    { "Rain Fix", "Rain fix" }, { "Close Game Fix", "Close game fix" } };
static uint32_t stays(uint32_t title) { for (int i = 0; i < N(STAYS); i++) if (joaat(STAYS[i].key) == title) return STAYS[i].v; return 0; }
static int games_own(const char *name) { for (int i = 0; i < N(GAMES_OWN); i++) if (!strcmp(GAMES_OWN[i].name, name)) return 1; return 0; }
static int starts_on(const char *group) { for (int i = 0; i < N(GROUPS); i++) if (!strcmp(GROUPS[i].name, group)) return GROUPS[i].def; return -1; }

static char text[1 << 20];
static const char *whole(const char *path) {
    FILE *f = fopen(path, "rb"); assert(f);
    size_t n = fread(text, 1, sizeof text - 1, f); fclose(f); assert(n && n < sizeof text - 1); text[n] = 0;
    return text;
}
/* The Default column of the README's tables: "| Name | default |", "| Name, Name | off |". -1 = the row is not there. */
static int in_readme(const char *name) {
    size_t len = strlen(name);
    for (const char *l = text; (l = strstr(l, "\n| ")); ) {
        const char *cell = l += 3, *end = strstr(l, " | ");
        if (!end || strchr(l, '\n') < end) continue;
        for (const char *p = cell; (p = strstr(p, name)) && p < end; p++) {
            if ((p != cell && p[-2] != ',') || !(p + len == end || p[len] == ',' || !strncmp(p + len, " (experimental) |", 17) || !strncmp(p + len, " and its six rows", 17))) continue;
            const char *v = end + 3;
            if (!strncmp(v, "on for 01.002.001, off for 01.003.001 |", 39)) return HAS_CLOSE_HANG;
            if (!strncmp(v, "on |", 4)) return 1;
            if (!strncmp(v, "off |", 5) || !strncmp(v, "Story |", 7)) return 0;
            int n; char bar; assert(sscanf(v, "%d %c", &n, &bar) == 2 && bar == '|'); return n;
        }
    }
    return -1;
}

int main(void) {
    g_mem = mmap(NULL, 0xE840000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(g_mem != MAP_FAILED);
    static uint8_t b[2048];
    for (int i = 0; i < N(g_names); i++) { assert(line_new((uint64_t)(uintptr_t)g_mem, &g_names[i], b, sizeof b) == (int)g_names[i].n); memcpy(at(g_names[i].rva), b, g_names[i].n); }
    uint32_t fields = 0;                                 /* the game's field numbers */
    for (uint64_t p; (p = q((uint8_t *)at(FIELDS) + 16 * fields)); fields++) { uint32_t v = 0x500 + fields; memcpy((void *)(uintptr_t)p, &v, 4); }
    uint32_t fixed = 0x700; assert(fields == 16 && !d(at(TAB_FIELD_FIXED))); memcpy(at(TAB_FIELD_FIXED), &fixed, 4);

    /* each row: its default is one it can have, and what the README says, but for the rows in GAMES_OWN */
    whole("../README.md");
    int rows = 0, not0 = 0, gyro = 0, own = 0;
    for (; q((uint8_t *)at(TAB_ROW_LIST) + 8 * rows); rows++) {
        uint8_t *o = row(rows); const uint32_t *r = record(o); const char *name = label(r[4]);
        assert(name && (o[0x44] == BOOL || o[0x44] == UINT) && (o[0x44] == UINT) == (r[6] != 0) && !(q(o + 0x46) & 4));   /* flag 4: the game never restores it */
        uint32_t v = def(o);
        if (v != stays(r[4]) || (o[0x44] == UINT && (v < r[10] || v > r[11]))) { fprintf(stderr, "%s: restored to %u, not %u\n", name, v, stays(r[4])); return 1; }
        int told = in_readme(name);
        if (told < 0) { assert(!strncmp(name, "Gyro ", 5)); gyro++; }                      /* "Gyro Aim and its six rows" */
        else if (games_own(name)) own++;
        else if (told != (int)v) { fprintf(stderr, "%s: restored to %u, the README's default is %d\n", name, v, told); return 1; }
        assert(field(o, d(at(TAB_FIELD_TITLE))) && !field(o, d(at(TAB_FIELD_FIXED))));
        not0 += v != 0;
    }
    assert(rows == 69 && gyro == 6 && own == N(GAMES_OWN) && not0 == N(STAYS));
    for (int i = 0; i < N(GAMES_OWN); i++) assert(starts_on(GAMES_OWN[i].group) == in_readme(GAMES_OWN[i].name));
    /* no other setting is on by default (FOV is the code behind two rows that are at 0), so none is on after Restore All but Leonida's own */
    for (int i = 0; i < N(GROUPS); i++) {
        int k = 0, o = 0;
        while (k < N(STAYS) && !(STAYS[k].group && !strcmp(STAYS[k].group, GROUPS[i].name))) k++;
        while (o < N(GAMES_OWN) && strcmp(GAMES_OWN[o].group, GROUPS[i].name)) o++;
        assert(k < N(STAYS) ? GROUPS[i].def == 1 : o < N(GAMES_OWN) || !GROUPS[i].def || !strcmp(GROUPS[i].name, "FOV"));
    }
    whole("vipatch.c"); assert(strstr(text, "g_gyr[6] = { 1, 1, 10, 10, 0, 0 };"));
    /* Radio Volume gets its number with Custom Radio off too, or it would stand at 0 and always have something to restore */
    const char *vol = strstr(text, "radvol_tick();"), *wait = strstr(text, "if (!g_stations_ready) continue;");
    assert(vol && wait && vol < wait);
    whole("camera_distance.h"); assert(strstr(text, "uint32_t v = g_on[i] ? (uint32_t)g_on[i] : 100u;"));

    /* Restore All: every row can be restored once it has another value, gets its default, and then there is nothing to restore */
    for (int i = 0; i < rows; i++) {
        uint8_t *o = row(i); const uint32_t *r = record(o);
        put(o, def(o)); assert(!can_be_restored(o));
        put(o, o[0x44] == BOOL ? !def(o) : def(o) == r[10] ? r[11] : r[10]); assert(can_be_restored(o));
    }
    for (int i = 0; i < rows; i++) restore(row(i));
    for (int i = 0; i < rows; i++) assert(!can_be_restored(row(i)) && get(row(i)) == stays(record(row(i))[4]));

    /* Radio Volume: one step at a time and the default from anywhere are the player's, any other jump and 0 are not */
    for (int last = 1; last <= 10; last++) for (uint32_t v = 0; v <= 10; v++)
        assert(!radvol_refused(v, last) == (v && (v == RADVOL_DEF || abs((int)v - last) <= 1)));
    printf("%d rows can be restored, %d of them to something else than 0 or off\n", rows, not0);
    return 0;
}
