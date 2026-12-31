/* needs: HAS_WORLD */
/* Jason's Look and Lucia's Look: a piece list of the game on the PC, laid out as in both versions, and the game's own way to build the two from it.
   What is seen of them, the skin tone too, with the row off, on and switched, at the first load and later, and what faces.h does with a list that is not as we know it.
   Hair and beard: whose numbers the hook would take, for every look with every choice of the rows for them alone.
   The body and the walk: only that they are asked for with the face; test_looks_body.c and test_looks_walk.c have the rest, in this made-up game with more in it (WITH_BODY, WITH_WALK). */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop

/* ---- the game's memory */
#ifndef WITH_BODY
#define MEM_PARTS 4
#endif
static struct { uint64_t at; uint8_t b[0x14000]; } g_mem[MEM_PARTS];
static const uint64_t g_base = 0x7000000, LISTS = 0x20000000, TABLE = 0x21000000, RECORDS = 0x22000000;
static int g_own_gone, g_writes, g_reads, g_stopped, g_dead, g_fail_at, g_fail_how;      /* how: 0 = refused, 1 = half of it arrives, 2 = refused from then on */
static int g_pid, g_closed, g_close_at;       /* the game closed, and nobody has asked yet; it does at this write */
static uint8_t *mem(uint64_t a, size_t n) {
    for (int i = 0; i < MEM_PARTS; i++) if (a >= g_mem[i].at && a + n <= g_mem[i].at + sizeof g_mem[i].b) return g_mem[i].b + (a - g_mem[i].at);
    return NULL;
}
static void put(uint64_t a, uint64_t v, size_t n) { memcpy(mem(a, n), &v, n); }
static uint64_t get(uint64_t a, size_t n) { uint64_t v = 0; memcpy(&v, mem(a, n), n); return v; }

static int tone_half(void);

/* ---- vipatch.c, live_code.h and log_check.h on this memory */
static long g_play_s;
static char logged[512], text[192], told[128]; static int verdict, said, notes; static const char *noted;
static uint8_t g_block[0x7E4]; static int g_own, g_own_pending, g_hook, g_block_fail;       /* the hair's box in the own memory block, its hook */
static int phys_rw(uint64_t a, void *b, size_t n, int w) {
    uint8_t *p = mem(a, n);
    g_reads++;
    assert(!g_own_gone);                   /* never through the page tables of a game that closed */
    if (a >= g_base + 0xE81E200 && a + n <= g_base + 0xE81E200 + sizeof g_block) {
        assert(g_own);
        if (g_dead || (w && g_block_fail)) return -1;
        memcpy(w ? g_block + (a - g_base - 0xE81E200) : b, w ? b : g_block + (a - g_base - 0xE81E200), n);
        return 0;
    }
    if (!p || g_dead) return -1;
    if (!w) { memcpy(b, p, n); return 0; }
    assert(g_stopped);
    if (++g_writes == g_close_at) g_closed = 1;
    if (g_fail_how == 2 && g_fail_at && g_writes >= g_fail_at) return -1;
    if (g_writes == g_fail_at) { if (g_fail_how) memcpy(p, b, n / 2); return g_fail_how ? 0 : -1; }   /* refused, or only half of it arrives */
    int half = tone_half();
    memcpy(p, b, n);
    assert(half || g_fail_at || !tone_half());
    return 0;
}
static const char *const CFG[] = { LUCIA_FACES(LUCIA_AS) JASON_FACES(JASON_AS) JASON_HAIRS JASON_BEARDS LUCIA_HAIRS };
static int g_on[sizeof CFG / sizeof *CFG];
static int cfg_index(const char *k) { int i = 0; while (strcmp(k, CFG[i])) assert(++i < (int)(sizeof CFG / sizeof *CFG)); return i; }
static void (*g_between)(void);           /* what the game does between our look and the stop */
static int g_no_stop, g_closes;
static int game_stop(void) { assert(!g_own_gone); if (g_closes) g_own_gone = 1; if (g_no_stop || g_closes) return -1; if (g_between) { g_between(); g_between = NULL; } g_stopped = 1; return 0; }
static void game_cont(void) { assert(g_stopped); g_stopped = 0; }
static void lg(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(logged, sizeof logged, f, a); va_end(a); said++; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(told, sizeof told, f, a); va_end(a); notes++; }
enum { CHECK_WRONG, CHECK_OK, CHECK_WAITS };
static char off_text[2][192];             /* the line for a look that is off, Jason's and Lucia's */
static void check_value(const char *n, int ok, const char *f, ...) {
    const int off = !strcmp(n, "Jason's Look") ? 1 : !strcmp(n, "Lucia's Look") ? 2 : 0; char *to = off ? off_text[off - 1] : text;
    if (off) assert(ok == 2); else { noted = n; verdict = ok; }
    va_list a; va_start(a, f); vsnprintf(to, sizeof text, f, a); va_end(a);
}
__attribute__((unused)) static void check_none(const char *n) { assert(!strcmp(n + 5, "'s Look")); off_text[*n == 'L'][0] = 0; }
static int check_late(int *looks, int bad, int most) { *looks = !bad ? 0 : *looks <= most ? *looks + 1 : *looks; return *looks > most; }   /* log_check.h */
__attribute__((unused)) static int own_gone(int pid) { (void)pid; return g_own_gone |= g_closed; }
static int live_state(const struct pline *l, int n) { assert(l == gLH && n == 3 && !g_own_gone); return g_hook; }
static int g_other_code;                  /* the cave of the hook is not ours */
enum { S_ORIG, S_DONE, S_MIXED };
static int lines_state(const struct pline *l, int n) { assert(l == gLH && n == 1); return g_other_code ? S_MIXED : S_DONE; }
static int live_write(const struct pline *l, int n, int on) { assert(l == gLH && n == 3 && g_own && !g_own_gone); g_hook = on; return 0; }
#ifndef WITH_BODY
#define LEONIDA_LOOKS_BODY_H
static int g_body[2]; static const char g_body_why[] = "";      /* whose body was asked for last */
static int body_put(int who, int set) { g_body[who] = set; return 0; }
static const char *body_of(int who, int set) { (void)who; return set ? "" : NULL; }
#endif
#ifndef WITH_WALK
#define LEONIDA_LOOKS_WALK_H
#define WALK_LATER (-3)
static int g_walk[2]; static const char g_walk_why[] = "";      /* whose walk was asked for last */
static int walk_put(int who, int set) { g_walk[who] = set; return 0; }
static const char *walk_of(int who, int set) { (void)who; return set ? "" : NULL; }
#endif
#include "faces.h"
static int P;                             /* the one that is looked at: FACE_OF_JASON or FACE_OF_LUCIA */
#define F (&FACES[P])
#define PLACE(i) (F->place[i])
#define VAL(i, w) (F->set[w].v[PLACE(i).n] + (PLACE(i).kind == FACE_OWN && F->set[w].v[PLACE(i).n] ? g_base : 0))      /* as it stands in the game */
#define ON(w) g_on[cfg_index(F->cfg[w])]

/* ---- the game: a list of pieces, and the two as they are built from it */
#define GROUPS_N 8
static const uint32_t OTHER[] = { 0x1FFA54DC, 0x5CA56403, 0x1DA907AF, 0xDA41B1AE };   /* pieces the rows do not write to */
static uint64_t record_at(int k) { return RECORDS + 0x58 * (uint64_t)k; }
static uint64_t states_at(int k) { return RECORDS + 0x1000 + 0x800 * (uint64_t)k; }
static void list_add(uint32_t number, uint32_t index) {
    uint32_t g = number >> 7 & (GROUPS_N - 1);
    for (;; g = (g + 1) & (GROUPS_N - 1)) for (uint32_t i = 0; i < 16; i++) {
        uint64_t at = TABLE + g * 0xD0;
        if (get(at + i, 1) != 0x80) continue;
        put(at + i, number & 0x7F, 1); put(at + 0x10 + 12 * i, number, 4); put(at + 0x14 + 12 * i, index, 4);
        return;
    }
}
/* what the leads wear, from the game's files: based on the records above, with states of their own that are empty in the file, or without any */
static const struct { uint32_t worn, base; int who, states; } WORN[] = {
    { 0x1FFA54DC, 0x39A585A5, FACE_OF_JASON, 0 }, { 0x90355D25, 0xCB3B9D2C, FACE_OF_JASON, 3 },
    { 0x144E6EE3, 0x202CC73F, FACE_OF_LUCIA, 1 }, { 0xA4EE28A8, 0xB6693D58, FACE_OF_LUCIA, 1 }, { 0x9B098D4E, 0xDDE93772, FACE_OF_LUCIA, 1 },
};
#define WORN_N (int)(sizeof WORN / sizeof *WORN)
static uint32_t base_of(uint32_t piece) { for (int i = 0; i < WORN_N; i++) if (WORN[i].worn == piece) return WORN[i].base; return 0; }
static uint32_t states_of(uint32_t piece) {
    for (int i = 0; i < WORN_N; i++) if (WORN[i].worn == piece) return (uint32_t)WORN[i].states;
    return piece == 0xCB3B9D2C || piece == 0xB5725A4F || piece == 0xA0A8A4CA ? 3 : piece == 0x5BA5864B ? 4 : piece == 0x7D49E472 || piece == 0x0C3EF4A5 ? 2 : 1;
}
static uint64_t record_of(uint32_t piece) { for (int k = 0; k < 40; k++) if (get(record_at(k), 4) == piece) return record_at(k); return 0; }
/* the game, once after it has read the file (0x2A7A450): what a state of a worn piece leaves empty it takes from the same state of the base */
static void fill(int from, int to) {
    for (int i = from; i < to; i++) for (int k = 0; k < WORN[i].states; k++) {
        uint64_t own = get(record_of(WORN[i].worn) + 0x10, 8) + 0xB8 * (uint64_t)k, base = get(record_of(WORN[i].base) + 0x10, 8) + 0xB8 * (uint64_t)k;
        if (get(own + 8, 8) && get(own + 8, 8) != get(base + 8, 8)) continue;
        for (uint64_t at = 8; at <= 0x20; at += 8) if (!get(own + at, 8)) put(own + at, get(base + at, 8), 8);
    }
}
/* what is drawn for a field of a state of a worn piece: its own number, or where it has none the base's */
static uint64_t drawn(int i, uint32_t state, uint32_t field) {
    uint64_t r = record_of(WORN[i].worn), v = state < get(r + 0xC, 4) ? get(get(r + 0x10, 8) + 0xB8 * (uint64_t)state + field, 8) : 0;
    return v ? v : get(get(record_of(WORN[i].base) + 0x10, 8) + 0xB8 * (uint64_t)state + field, 8);
}
static int first_record(int who) { return who == FACE_OF_LUCIA ? FACES[FACE_OF_JASON].pieces : 0; }
static uint64_t number_of(int who, int i) {   /* where the test itself put number i */
    const struct face_place *p = &FACES[who].place[i];
    if (p->kind == FACE_RECORD) return record_at(first_record(who) + p->piece) + p->key;
    uint64_t s = states_at(first_record(who) + p->piece);
    if (p->kind == FACE_FIELD || p->kind == FACE_WORN || p->kind == FACE_OWN) return s + 0xB8 * (uint64_t)p->state + p->key;
    if (p->kind == FACE_TONE_KEY) return s + 0x340;
    if (p->kind == FACE_TATTOO_KEY) return s + 0x370;       /* the third and last entry */
    return p->kind == FACE_PICTURE ? s + 0x330 : s + 0x500 + 8 * (uint64_t)i;
}
static uint64_t number_at(int i) { return number_of(P, i); }
/* two numbers of a place that differ only in the half that arrives first: a write cut in the middle is complete */
static int half_is_all(int i, int a, int b) { return face_size(&PLACE(i)) == 8 && VAL(i, a) >> 32 == VAL(i, b) >> 32; }
/* the lower body, as the game's files have it: the skin's class and two more entries. The tone of the one played is what its list says */
static const uint32_t LOWER[] = { 0x25789079, 0x07D27AF3 }, CLASS[] = { 0xBCD99747, 0x9311440F };
static uint64_t lower_at(int who) { for (int k = 0;; k++) { assert(k < 30); if (get(record_at(k), 4) == LOWER[who]) return states_at(k) + 0x340; } }
static uint32_t tone_drawn(int who) {     /* 0 = the entry is still the skin's class, with the game's own number */
    uint64_t e = lower_at(who); uint32_t key = (uint32_t)get(e, 4), value = (uint32_t)get(get(e + 0x10, 8), 4);
    assert(key < get(e + 0x18, 4) && get(e + 0x18, 4) < get(e + 0x30, 4) && get(e + 8, 4) == 1);
    if (key == 0x0E56E910) { assert(value == CLASS[who]); return 0; }
    assert(key == 0x0D6DE047 && value != CLASS[who]); return value;
}
static int tone_half(void) {              /* the key of a tone with the class behind it: no single write may leave that */
    for (int who = 0; who < FACE_PLAYERS; who++) { uint64_t e = lower_at(who); if (get(e, 4) == 0x0D6DE047 && get(get(e + 0x10, 8), 4) == CLASS[who]) return 1; }
    return 0;
}
static void own_numbers(void) {
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < FACES[w].places; i++) put(number_of(w, i), FACES[w].set[0].v[FACES[w].place[i].n], face_size(&FACES[w].place[i]));
}
#ifdef WITH_BODY
static void body_memory(void);
static void body_files(void);
#endif
#ifdef WITH_WALK
static void walk_memory(void);
static void walk_files(void);
#endif
static int g_unfilled;                    /* the list is there, its worn pieces are still empty */
static void read_files(int list) {        /* the game reads its piece file into one of its lists */
    uint64_t l = LISTS + 0x30 * (uint64_t)list;
    int k = 0;
    put(g_base + FACE_LISTS, LISTS, 8); put(g_base + FACE_LISTS - 4, (uint64_t)list + 1, 4);
    for (uint32_t g = 0; g < GROUPS_N; g++) memset(mem(TABLE + g * 0xD0, 16), 0x80, 16);
    for (uint32_t i = 0; i < 40; i++) list_add(0x5000u + (i << 10) + (F->piece[1] & 0x3FF), 39);   /* the eyes' group is full: they are in a later one */
    for (int w = 0; w < FACE_PLAYERS; w++) for (int n = 0; n < FACES[w].pieces; n++, k++) {
        uint64_t r = record_at(k), s = states_at(k);
        put(r, FACES[w].piece[n], 4); list_add(FACES[w].piece[n], (uint32_t)k);
        put(r + 4, base_of(FACES[w].piece[n]), 4);
        put(r + 0xC, states_of(FACES[w].piece[n]), 4); put(r + 0x10, s, 8);
        if (base_of(FACES[w].piece[n])) continue;      /* a worn one has no picture and no entry of its own */
        put(s + 0x30, s + 0x300, 8); put(s + 0x38, 2, 2); put(s + 0x300, 0x11111111, 4); put(s + 0x308, s + 0x300, 8);
        put(s + 0x310, 0x2633887D, 4); put(s + 0x318, s + 0x328, 8);
    }
    for (int i = 0; i < 4; i++, k++) { put(record_at(k), OTHER[i], 4); put(record_at(k) + 4, base_of(OTHER[i]), 4); list_add(OTHER[i], (uint32_t)k); }
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0, n[FACE_PIECES] = { 0 }; i < FACES[w].places; i++) if (FACES[w].place[i].kind == FACE_VALUE) {
        int h = first_record(w) + FACES[w].place[i].piece;
        uint64_t e = states_at(h) + 0x340 + 0x18 * (uint64_t)++n[FACES[w].place[i].piece];
        put(record_at(h) + 0x30, states_at(h) + 0x340, 8); put(record_at(h) + 0x38, 6, 2);
        const uint64_t before = 4 * (uint64_t)FACES[w].place[i].state;      /* the values of the entry before ours */
        put(e, FACES[w].place[i].key, 4); put(e + 8, before / 4 + 1, 4); put(e + 0x10, number_of(w, i) - before, 8);
        if (before) put(number_of(w, i) - 4, 0x775184B7, 4);
    }
    for (int w = 0; w < FACE_PLAYERS; w++) {
        int h = first_record(w) + 4; uint64_t e = states_at(h) + 0x340; assert(FACES[w].piece[4] == LOWER[w]);
        put(record_at(h) + 0x30, e, 8); put(record_at(h) + 0x38, 3, 2);
        put(e + 8, 1, 4); put(e + 0x10, number_of(w, FACES[w].places - 2), 8); put(e + 0x18, 0x2D497CDB, 4); put(e + 0x30, 0x3A57A0FC, 4);
    }
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < FACES[w].places; i++) if (FACES[w].place[i].kind == FACE_TATTOO) {
        int h = first_record(w) + FACES[w].place[i].piece; uint64_t e = states_at(h) + 0x340;
        put(record_at(h) + 0x30, e, 8); put(record_at(h) + 0x38, 3, 2); if (!get(e, 4)) put(e, 0x0E56E910, 4); put(e + 0x18, 0x2D497CDB, 4); put(e + 0x38, 1, 4); put(e + 0x40, number_of(w, i), 8);
    }
#ifdef WITH_BODY
    body_files();
#endif
#ifdef WITH_WALK
    walk_files();
#endif
    own_numbers();
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < FACES[w].places; i++) if (FACES[w].place[i].kind == FACE_WORN) put(number_of(w, i), 0, 8);
    if (!g_unfilled) fill(0, WORN_N);
    put(l + 0x10, RECORDS, 8); put(l + 0x18, GROUPS_N, 4); put(l + 0x20, TABLE, 8); put(l + 0x28, 1, 1);
}
/* the skin tone each of them wears a piece for, from the game's files; Raul has none and gets the one of his skin's class;
   0 = no tone of ours, Cal keeps Jason's */
static const struct { const char *name; uint32_t tone; } TONES[] = {
    { "Jason", 0 }, { "Cal", 0 }, { "Brian", 0xC9575610 }, { "Kent Paul", 0xC9575610 }, { "Raul", 0xF0D8A63D }, { "Donnie", 0x45904F60 },
    { "Dre'Quan", 0x1FA4F56F }, { "Boobie", 0x0B8C7E94 }, { "Skunk Ape", 0 }, { "Gallo", 0x35076946 }, { "Todd", 0xC9575610 }, { "Kirk", 0xB061EE76 },
    { "Lucia", 0 }, { "Mandy", 0x45904F60 }, { "Vicki", 0xEFA5445E }, { "Andrea", 0xCD7A3A1D }, { "Roxy", 0x6F55C0B9 }, { "Bae-Luxe", 0xC988FFD6 },
};
static uint32_t tone_of(const char *name) { size_t k = 0; while (strcmp(TONES[k].name, name)) assert(++k < sizeof TONES / sizeof *TONES); return TONES[k].tone; }
static int g_seen;                        /* whose face the player sees; -1 = parts of two people */
static void build(void) {             /* a load, a change of clothes */
    assert(!g_stopped);
    g_seen = -1;
    for (int w = 0; w < F->sets; w++) {
        int i = 0;
        while (i < F->places && (PLACE(i).kind == FACE_WORN || get(number_at(i), face_size(&PLACE(i))) == VAL(i, w))) i++;
        for (int k = 0; i == F->places && k < WORN_N; k++) for (int p = 0; WORN[k].who == P && p < F->places; p++)
            if (PLACE(p).kind == FACE_FIELD && F->piece[PLACE(p).piece] == WORN[k].base && drawn(k, (uint32_t)PLACE(p).state, PLACE(p).key) != VAL(p, w)) i = -1;
        if (i == F->places) g_seen = w;
    }
    if (g_seen >= 0) assert(tone_drawn(P) == tone_of(F->set[g_seen].name));
}
static void new_game(void) {
    memset(g_mem, 0, sizeof g_mem);
    g_mem[0].at = (g_base + FACE_LISTS) & ~0xFFFull; g_mem[1].at = LISTS; g_mem[2].at = TABLE; g_mem[3].at = RECORDS;
#ifdef WITH_BODY
    body_memory();
#endif
#ifdef WITH_WALK
    walk_memory();
#endif
    memset(g_on, 0, sizeof g_on); g_play_s = 0; g_writes = g_reads = said = notes = 0; g_dead = g_unfilled = g_fail_at = g_no_stop = g_closes = g_own_gone = g_closed = g_close_at = 0; text[0] = logged[0] = told[0] = 0; verdict = -1; noted = NULL; g_seen = -1;
    memset(g_block, 0, sizeof g_block); g_own = 1; g_own_pending = g_hook = g_block_fail = g_other_code = 0; memset(off_text, 0, sizeof off_text);
    face_new_game();
}
static void second(int seconds) { while (seconds--) { if (g_mem[0].at && g_play_s) g_play_s++; face_tick(); for (int i = 0; i < 20; i++) face_early(); } }
static int row(int v) {                   /* orow_tick: a switch in the tab */
    int r = P == FACE_OF_JASON ? jar_set(v) : lur_set(v);
    if (!r) for (int w = 1; w < F->sets; w++) ON(w) = v == w;
#ifndef WITH_BODY
    if (!r) assert(g_body[P] == v);
#endif
#ifndef WITH_WALK
    if (!r) assert(g_walk[P] == v);
#endif
    return r;
}
static int row_is(void) { return P == FACE_OF_JASON ? jar_get() : lur_get(); }
static uint8_t g_was[sizeof g_mem];
static void keep(void) { memcpy(g_was, g_mem, sizeof g_mem); }
static int changed(void) { return memcmp(g_was, g_mem, sizeof g_mem) != 0; }
static void playing(int list) { new_game(); read_files(list); g_play_s = 1; second(20); build(); keep(); g_writes = said = 0; }
static void between_closes(void) { g_closed = 1; }
static void between_numbers(void) { put(number_at(4), 0x77777777, 4); }

/* the hair: what the hook (asm/looks_hair.asm, test_looks_hair.c) would take now, hair and beard << 8. -1 = something is not as it should be */
static int hair_is(int who) {
    const struct lh_box *b = (const struct lh_box *)g_block; int is = 0;
    static const uint16_t none[FACE_PLAYERS][LH_PARTS];
    if (!memcmp(b->sel, none, sizeof none)) return g_hook ? -1 : 0;
    for (int p = 0; p < FACE_PLAYERS; p++) for (int w = 1; w < FACES[p].sets; w++) {
        const struct lh_slot *t = &b->slot[p * LH_EACH + w - 1]; const uint64_t *v = FACES[p].set[w].v + FACE_HAIR;
        if (memcmp(t->of[LH_HAIR], v, 32) || memcmp(t->of[LH_BEARD], v + 4, 32) || t->colour != v[8] || t->skin[LH_HAIR] != v[9] || t->skin[LH_BEARD] != v[10] || t->tint != v[11]) return -1;
        if (!t->skin[LH_HAIR] != !strcmp(FACES[p].set[w].name, "Kirk") || (!t->skin[LH_HAIR] && memcmp(v, v + 4, 32)) || !v[0] || !v[1] || !v[2] || !v[3] || !t->colour || !v[4] != (p == FACE_OF_LUCIA) || (!t->tint != !t->skin[LH_BEARD]) != (!strcmp(FACES[p].set[w].name, "Skunk Ape") || !strcmp(FACES[p].set[w].name, "Todd"))) return -1;
    }
    if (g_hook != 1) return -1;
    for (int part = 0; part < LH_PARTS; part++) {
        int s = b->sel[who][part];
        if (s && (s <= who * LH_EACH || s >= who * LH_EACH + FACES[who].sets)) return -1;
        is |= (s ? s - who * LH_EACH : 0) << 8 * part;
    }
    return is;
}
#define BOTH(w) ((w) | (P == FACE_OF_JASON ? (w) << 8 : 0))      /* a look's hair and beard; Lucia has no beard */
#define PART(p, v) g_on[cfg_index(F->part[p].cfg[v])]
static int hair_row(int part, int v) {    /* orow_tick for the rows for hair and beard alone */
    int (*const set[][2])(int) = { { jhr_set, jbr_set }, { lhr_set, NULL } };
    int r = set[P][part](v);
    if (!r) for (int k = 1; k < F->part[part].n; k++) PART(part, k) = v == k;
    return r;
}
static int hair_row_is(int part) { int (*const get[][2])(void) = { { jhr_get, jbr_get }, { lhr_get, NULL } }; return get[P][part](); }

/* the tab's row and README name them as they are in face_numbers.h, with the right numbers */
static void named(const char *file, const char *row, const char *from, int first, int people, const char *end) {
    static char all[200000]; char want[256];
    FILE *f = fopen(file, "r"); assert(f); all[fread(all, 1, sizeof all - 1, f)] = 0; fclose(f);
    char *at = strstr(all, row), *stop = at; assert(at); for (int i = 0; i < 4 && stop; i++) stop = strchr(stop + 1, '\n');
    int n = snprintf(want, sizeof want, "%s", from);
    for (int w = 1; w <= people; w++) n += snprintf(want + n, sizeof want - (size_t)n, "%s%d = %s", w > 1 || *from ? ", " : "", w + first - 1, F->set[w].name);
    snprintf(want + n, sizeof want - (size_t)n, "%s", end);
    char *hit = strstr(at, want); assert(hit && hit < stop);
    if (*end == '.') { snprintf(want, sizeof want, ", %d),\n", people + first - 1); hit = strstr(at, want); assert(hit && hit < stop); }
}

int main(void) {
    /* off by default; an old settings.txt of VI-Patch does not switch it on: its two names are dropped and are none of ours */
    int found = 0;
    for (size_t i = 0; i < sizeof GROUPS / sizeof GROUPS[0]; i++) {
        assert(!strcasestr(GROUPS[i].name, "replaces Lucia"));
        for (size_t k = 0; k < sizeof CFG / sizeof *CFG; k++) if (!strcmp(GROUPS[i].name, CFG[k])) { assert(!GROUPS[i].def && supported_setting(&GROUPS[i])); found++; }
    }
    assert(found == sizeof CFG / sizeof *CFG && found == 3 * FACES[0].sets + 2 * FACES[1].sets - 3 && FACES[0].part[LH_BEARD].n == FACES[0].sets)      /* Kirk has no beard to pick */;
    char line[4096]; int dropped = 0;
    FILE *f = fopen("main.c", "r"); assert(f);
    while (fgets(line, sizeof line, f)) if (strstr(line, "DROPPED[] =")) dropped = strstr(line, "\"Mandy replaces Lucia\"") && strstr(line, "\"Vicky replaces Lucia\"") && !strstr(line, "Lucia as");
    fclose(f); assert(dropped);

    /* the numbers themselves: compared with the piece files of both versions, so a slip of the finger shows here. One sum for each face, by name */
    static const struct { const char *name; uint64_t sum; } SUMS[] = {
        { "Jason", 0xf5a2900d5e3f7db0ull },
        { "Cal", 0x3853136fb9100318ull },
        { "Brian", 0x222c21ffe0106440ull },
        { "Kent Paul", 0xe6b9f545dfce6f26ull },
        { "Raul", 0x39e7804609a871b3ull },
        { "Donnie", 0x4c3d861740383a7dull },
        { "Dre'Quan", 0x04f4eb2f7ba14a71ull },
        { "Boobie", 0xe66250af020e2495ull },
        { "Skunk Ape", 0xe3dafb5603889faaull },
        { "Gallo", 0x128c9a094fd8a36full },
        { "Todd", 0x554a3dab3833b323ull },
        { "Kirk", 0x4ef6f911ae9dce4bull },
        { "Lucia", 0x224aeba385d215c5ull },
        { "Mandy", 0xbc19808e9aeb4228ull },
        { "Vicki", 0x02ec843c491d3bb7ull },
        { "Andrea", 0xcf9f90f14187d31bull },
        { "Roxy", 0xd07feed7c3fb653eull },
        { "Bae-Luxe", 0x08e527ac9a635aa3ull },
    };
    for (P = 0; P < FACE_PLAYERS; P++) for (int w = 0; w < F->sets; w++) {
        uint64_t sum = 0xcbf29ce484222325ull; size_t k = 0;
        for (int i = 0; i < FACE_NUMBERS; i++) for (int b = 0; b < 64; b += 8) sum = (sum ^ (F->set[w].v[i] >> b & 0xFF)) * 0x100000001b3ull;
        while (k < sizeof SUMS / sizeof *SUMS && strcmp(SUMS[k].name, F->set[w].name)) k++;
        if (k == sizeof SUMS / sizeof *SUMS || SUMS[k].sum != sum) { printf("{ \"%s\", 0x%016llxull },\n", F->set[w].name, (unsigned long long)sum); fflush(stdout); found = 0; }
    }
    assert(found);

    for (P = 0; P < FACE_PLAYERS; P++) {
    /* what goes along with the face starts with the worn pieces and ends with the key of the tone */
    assert(PLACE(F->places - F->along - 1).kind != FACE_WORN && PLACE(F->places - F->along).kind == FACE_WORN && PLACE(F->places - 1).kind == FACE_TONE_KEY);
    char row_key[40]; snprintf(row_key, sizeof row_key, "\"%s\", \"%s's Look\"", P == FACE_OF_JASON ? "vip_jason_look" : "vip_lucia_look", F->who);
    named("port/tabrows.py", row_key, "0 = Off", 1, F->sets - 1, ".");
    snprintf(row_key, sizeof row_key, "| %s's Look (experimental)", F->who); named("../README.md", row_key, "", 1, F->sets - 1, ":");
    for (int part = 0; part < LH_PARTS && F->part[part].n; part++) {
        char from[80]; const char *kind = part ? "Beard" : "Hair", *own = P == FACE_OF_JASON ? "his" : "her";
        snprintf(row_key, sizeof row_key, "\"%s's %s\"", F->who, kind); snprintf(from, sizeof from, "0 = as %s's Look says, 1 = %s own", F->who, own); named("port/tabrows.py", row_key, from, 2, F->part[part].n - 2, ".");
        snprintf(row_key, sizeof row_key, "| %s's %s (experimental)", F->who, kind); snprintf(from, sizeof from, "1 = %s own", own); named("../README.md", row_key, from, 2, F->part[part].n - 2, ":");
    }
    /* off: nothing is written, and after one look nothing is read either */
    new_game(); second(5); assert(!said); read_files(0); keep(); second(1); g_play_s = 1; build(); assert(g_seen == 0 && !changed() && !g_writes);
    second(2); g_reads = 0; second(100); assert(!g_reads && !notes && !text[0]);

    for (int w = 1; w < F->sets; w++) {
        const int o = w % (F->sets - 1) + 1;       /* another one */
        /* on before the start: in before anybody is built the first time, less than a second after the list is there, and quiet until then */
        new_game(); ON(w) = 1; second(30); assert(!said && !notes && !g_writes);
        read_files(0); face_early(); build(); assert(g_seen == w && g_writes == F->places && said == 2);
        /* the game reads its own file over it while it loads */
        own_numbers(); face_early(); build(); assert(g_seen == w); g_play_s = 1; second(1);
        assert(verdict == CHECK_OK && !strcmp(noted, F->cfg[w]) && strstr(text, F->set[w].name));
        g_writes = said = 0; second(300); assert(!g_writes && !said && !notes);
        /* and later in the game */
        own_numbers(); second(1); build(); assert(g_seen == w && strstr(logged, "after a load"));

        /* switched live: seen when the game builds them again; another one; off is byte for byte the game's */
        playing(0); assert(g_seen == 0 && row_is() == 0 && !row(w) && row_is() == w && g_writes == F->places); second(2); assert(g_seen == 0);
        build(); assert(g_seen == w && g_writes == F->places);
        assert(!row(o)); build(); assert(g_seen == o); assert(!row(0)); assert(!changed()); build(); assert(g_seen == 0);
        second(2); g_reads = 0; second(50); assert(!g_reads && !changed());

        /* the worn pieces are filled only after the list is there: the look goes in before that, the game fills them from it, and off takes it out there
           too. Then one that is filled in the moment of the write, and one the last Leonida did not know: only the base was the other one's */
        new_game(); g_unfilled = 1; ON(w) = 1; read_files(0); face_early(); build(); assert(g_seen == w); fill(0, WORN_N); build(); assert(g_seen == w);
        g_play_s = 1; second(2); assert(verdict == CHECK_OK && g_seen == w); { int n = g_writes; second(50); assert(g_writes == n); }
        assert(!row(o)); build(); assert(g_seen == o); assert(!row(0)); build(); assert(!g_seen); { static uint8_t off[sizeof g_mem]; memcpy(off, g_mem, sizeof g_mem); g_unfilled = 0; read_files(0); assert(!memcmp(off, g_mem, sizeof g_mem)); }
        new_game(); g_unfilled = 1; read_files(0); fill(0, 2); fill(2, 3); ON(w) = 1; face_early(); fill(3, WORN_N); build(); assert(g_seen == w); assert(!row(0)); build(); assert(!g_seen);
        playing(0); row(w); for (int i = 0; i < F->places; i++) if (PLACE(i).kind == FACE_WORN) put(number_at(i), VAL(i, 0), 8);
        build(); assert(g_seen == -1); second(2); build(); assert(g_seen == w && !notes); assert(!row(0) && !changed());

        /* Leonida is started again in a running game: the own face when the row is off now, the other one's when it changed */
        playing(0); row(w); face_new_game(); ON(w) = 0; second(2); assert(!changed());
        row(w); face_new_game(); ON(w) = 0; ON(o) = 1; second(2); build(); assert(g_seen == o);

        /* Leonida started again while the list is away for a moment: the hair of the look stays, longer: with his own face goes his own hair */
        for (int how = 0; how < 2; how++) {
            playing(0); assert(!row(w)); put(LISTS + 0x28, 0, 1); face_new_game(); said = 0;
            for (int k = 0; k < 3; k++) { second(1); assert(hair_is(P) == BOTH(w) && !said && !notes); }
            if (how) { second(8); assert(!hair_is(P) && notes == 1 && verdict == CHECK_WRONG); }
            put(LISTS + 0x28, 1, 1); second(2); build(); assert(g_seen == w && hair_is(P) == BOTH(w) && verdict == CHECK_OK && notes == how);
        }
        /* off late in the game, and refused for a while: it goes on until it is done. Numbers that nobody knows end it after four looks */
        for (int how = 0; how < 2; how++) {
            playing(0); row(w); if (how) { g_fail_at = 1; g_fail_how = g_writes = 0; } else g_no_stop = 1;
            assert(!row(0)); for (int k = 0; k < 30; k++) { g_writes = 0; second(1); } build(); assert(g_seen == w && !notes);
            g_no_stop = g_fail_at = 0; second(2); build(); assert(!g_seen && !changed()); g_reads = 0; second(50); assert(!g_reads);
        }
        playing(0); put(number_at(0), 5, 8); face_new_game(); second(8); g_reads = said = 0; second(50); assert(!g_reads && !said && !notes);
        /* the hair goes with the face: in with it, another one's, out without a trace; found again by a Leonida that is started later */
        int teeth = 0; for (int i = 0; i < F->places; i++) teeth |= PLACE(i).kind == FACE_OWN && VAL(i, w);      /* the list of his teeth is in the own block: without it he waits, never half of him */
        new_game(); g_own = 0; g_own_pending = 1; ON(w) = 1; read_files(0); face_early(); build(); assert(g_seen == (teeth ? 0 : w) && !hair_is(P)); if (teeth) assert(!g_writes);
        g_play_s = 1; second(1); assert(teeth ? verdict != CHECK_OK && !changed() : verdict == CHECK_WAITS && strstr(text, "not the hair") && !notes);
        if (teeth) { g_own = 1; second(2); build(); assert(g_seen == w); g_own = 0; }
        g_own_pending = 0; second(2); assert(verdict == CHECK_WRONG);      /* it could not be made */
        g_own = 1; second(1); assert(hair_is(P) == BOTH(w) && verdict == CHECK_OK && strstr(text, "hair of ") && strstr(text, ": 0 pieces"));
        playing(0); assert(!row(w) && hair_is(P) == BOTH(w) && !hair_is(!P)); assert(!row(o) && hair_is(P) == BOTH(o)); assert(!row(0) && !hair_is(P) && !g_hook);
        playing(0); row(w); face_new_game(); second(3); assert(hair_is(P) == BOTH(w)); ON(w) = 0; face_new_game(); g_own = 0; second(20); g_own = 1; second(2); assert(!hair_is(P) && !changed()); g_reads = 0; second(50); assert(!g_reads);
        playing(0); row(w); ((struct lh_box *)g_block)->slot[3].of[LH_HAIR][2] ^= 1; ((struct lh_box *)g_block)->sel[P][LH_BEARD] = 77; second(1); assert(hair_is(P) == BOTH(w));
        /* it cannot go in: the face stays, said once in the log and in CHECK, and off is taken */
        for (int how = 0; how < 2; how++) {
            playing(0); if (how) g_hook = -1; else g_block_fail = 1;
            if (teeth && !how) { assert(row(w) == -1 && !changed()); build(); assert(!g_seen); continue; }
            assert(!row(w)); build(); assert(g_seen == w); said = 0; second(20); assert(said == 1 && !notes && verdict == CHECK_WRONG && strstr(logged, " not in: ") && !((struct lh_box *)g_block)->sel[P][LH_HAIR]);
            assert(!row(0) && !changed());
        }
        /* a face that cannot go in brings no hair */
        playing(0); put(number_at(0), 5, 8); assert(row(w) == -1 && !hair_is(P)); ON(w) = 1; second(20); assert(!hair_is(P));

        /* a write that fails, or arrives by half: everything goes back, the row too, and the next second it works */
        for (int how = 0; how < 2; how++) for (int n = 1; n <= F->places; n++) {
            if (how && (VAL(face_nth(F, w, n - 1), w) == VAL(face_nth(F, w, n - 1), 0) || half_is_all(face_nth(F, w, n - 1), w, 0))) continue;   /* half of the same number is no fault */
            playing(0); g_fail_at = n; g_fail_how = how; assert(row(w) == -1 && row_is() == 0 && !changed() && !g_stopped); assert(!row(w)); build(); assert(g_seen == w);
        }
        /* the same from one look to another, and at off, which is taken: there the next second does it */
        for (int how = 0; how < 2; how++) for (int n = 1; n <= F->places; n++) {
            playing(0); row(w); g_writes = 0; g_fail_at = n; g_fail_how = how;
            if (!how || (VAL(face_nth(F, o, n - 1), w) != VAL(face_nth(F, o, n - 1), o) && !half_is_all(face_nth(F, o, n - 1), o, w))) { assert(row(o) == -1 && row_is() == w); build(); assert(g_seen == w); }
            g_fail_at = 0; assert(!row(o)); build(); assert(g_seen == o); assert(!row(0) && !changed());
            playing(0); row(w); g_writes = 0; g_fail_at = n; g_fail_how = how; assert(!row(0) && row_is() == 0); g_fail_at = 0; second(2); assert(!changed()); build(); assert(!g_seen);
        }
        /* every write refused from one on, putting back too: a skin alone out of place is mended in the next second or by the next start, with the row on
           or off; parts of two faces by the next switch of the row */
        for (int from = 0; from < 3; from++) for (int n = 1; n <= F->places; n++) for (int next = 0; next < 3; next++) {
            const int to = from == 2 ? o : from ? 0 : w;
            playing(0); if (from) row(w);
            g_writes = 0; g_fail_at = n; g_fail_how = 2; assert(row(to) == (to ? -1 : 0)); g_fail_at = 0;
            const int parts = tone_of(F->set[to].name) ? n > 1 && n <= F->places - F->along : n > F->along + 1;
            if (next) face_new_game();
            if (next == 2) for (int k = 1; k < F->sets; k++) ON(k) = k == w;
            if (!parts) { second(2); build(); assert(g_seen == row_is()); }
            assert(!row(w)); build(); assert(g_seen == w); assert(!row(0) && !changed()); build(); assert(!g_seen);
        }
        /* a number that is not known, each of them: nothing written, said once, and the row goes back */
        for (int i = 0; i < F->places; i++) {
            playing(0); put(number_at(i), 0x0123456789ABCDEFull, face_size(&PLACE(i))); keep();
            const char *what = PLACE(PLACE(i).kind == FACE_TONE_KEY || PLACE(i).kind == FACE_TATTOO_KEY ? i - 1 : i).what;      /* another key: the value behind it is not found */
            assert(row(w) == -1 && row_is() == 0 && !changed() && !g_writes && strstr(logged, what));
            face_new_game(); ON(w) = 1; second(30); assert(!changed() && notes == 1 && verdict == CHECK_WRONG && strstr(text, what));
            /* off is taken all the same, also when the row is switched to another one first: nothing written, and the log says why */
            assert(row(o) == -1 && row_is() == w); logged[0] = 0; assert(!row(0) && row_is() == 0 && !changed() && !g_writes && strstr(logged, "off, but nothing") && strstr(logged, what));
            second(30); assert(!changed() && notes == 1);
            /* Leonida was ended after i of the writes, and the next one starts: it leaves the mix alone, on or off, until the row is switched */
            for (int off = 0; off < 2 && i; off++) {
                playing(0); keep(); for (int k = 0; k < F->places; k++) put(number_at(k), VAL(k, (k < i) != off ? w : 0), face_size(&PLACE(k)));
                static uint8_t mixed[sizeof g_mem]; memcpy(mixed, g_mem, sizeof g_mem);
                if (i >= F->places - F->along) {      /* one face, and only the skin is another one's or half of one: mended, on and off */
                    ON(w) = 1; second(2); build(); assert(g_seen == w && verdict == CHECK_OK);
                    memcpy(g_mem, mixed, sizeof g_mem); face_new_game(); ON(w) = 0; second(2); assert(!changed());
                    continue;
                }
                ON(w) = 1; second(30); assert(!memcmp(mixed, g_mem, sizeof g_mem) && verdict == CHECK_WRONG && strstr(text, "mix"));
                face_new_game(); ON(w) = 0; second(30); assert(!memcmp(mixed, g_mem, sizeof g_mem) && !g_writes);
                /* a write that fails puts the mix back as it was */
                g_fail_at = 1 + face_nth(F, w, off ? 0 : i); g_fail_how = off; assert(row(w) == -1 && !memcmp(mixed, g_mem, sizeof g_mem)); g_fail_at = 0;
                if (off) { assert(!row(w)); build(); assert(g_seen == w); }
                ON(w) = 1; assert(!row(0) && !changed()); build(); assert(g_seen == 0);
            }
        }
        /* it changes between our look and the stop; the game cannot be stopped */
        playing(0); g_between = between_numbers; assert(row(w) == -1 && !g_writes && get(number_at(4), 4) == 0x77777777 && !g_stopped);
        playing(0); g_no_stop = 1; assert(row(w) == -1 && !changed());
        /* it closes while it stands still: nothing is written any more, also not back; in the middle of the writes, and with a write that is refused by that */
        playing(0); g_between = between_closes; assert(face_put(F, w, 0) == FACE_REFUSED && !changed() && !g_writes && !g_stopped);
        for (int n = 1; n <= F->places; n++) for (int how = 0; how < 2; how++) {
            playing(0); g_close_at = n; if (how) { g_fail_at = n; g_fail_how = 2; }
            int r = face_put(F, w, 0); assert(!g_stopped && (r == 1 ? g_writes == F->places && F->places - n < 16 : r == FACE_REFUSED && g_own_gone && (how ? g_writes == n : g_writes - n < 16)));
        }
        for (int n = 1; n <= F->places; n++) {       /* a write is refused, and it closes while the others are put back */
            playing(0); g_fail_at = n; g_fail_how = 0; g_close_at = n + 1;
            assert(face_put(F, w, 0) == FACE_REFUSED && !g_stopped && g_writes <= n + 16);
        }
        /* the second list; a list that is gone for a moment */
        playing(1); assert(!row(w)); build(); assert(g_seen == w);
        put(LISTS + 0x30 + 0x28, 0, 1); g_writes = 0; second(1); assert(!g_writes); put(LISTS + 0x30 + 0x28, 1, 1); second(1); assert(verdict == CHECK_OK);
        /* away for three looks: nothing is said, longer: once */
        put(LISTS + 0x30 + 0x28, 0, 1); second(3); assert(!notes && verdict == CHECK_OK); second(9); assert(notes == 1 && verdict == CHECK_WRONG);
        put(LISTS + 0x30 + 0x28, 1, 1); second(1); assert(verdict == CHECK_OK && notes == 1);
        /* in the main menu, before the list is there: the row keeps the choice */
        new_game(); assert(!row(w)); read_files(0); second(1); build(); assert(g_seen == w);
    }

    /* the colours by name, and hair and beard alone leave them as they are */
    if (P == FACE_OF_JASON) {
        const uint64_t eyes = states_at(first_record(P) + 5) + 0x340 + 0x18, arms = states_at(first_record(P) + 9) + 0x340 + 0x18, brows = states_at(first_record(P) + 10) + 0x340 + 0x18;
#define NAME(e, k) (uint32_t)get(get((e) + 0x10, 8) + 4 * (k), 4)
        playing(0); assert(!hair_row(LH_HAIR, 7) && !hair_row(LH_BEARD, 8) && !changed() && NAME(eyes, 0) == 0xA1C395D3 && NAME(arms, 1) == 0xC91DC6D8 && NAME(brows, 1) == 0x0627EC50);
        assert(!row(7) && NAME(eyes, 0) == 0xE7DCB546 && NAME(eyes + 0x18, 0) == 0xE7DCB546 && NAME(arms, 0) == 0x775184B7 && NAME(arms, 1) == 0x2F94D443 && NAME(brows, 1) == 0x0627EC50);
        const uint64_t fur = get(record_of(0x0C3EF4A5) + 0x10, 8) + 8; int ape = 8;      /* the fur in both forms, and Off or anybody else takes it away */
        assert(!row(ape) && NAME(eyes, 0) == 0x4235A15D && NAME(brows, 1) == 0xB19B3C23 && get(fur, 8) == 0x13DA4826E6969A1B && !memcmp(mem(fur + 0xB8, 32), F->set[ape].v + 23, 32) && get(fur + 0xB8, 8) == get(fur, 8));
        const uint64_t chest = get(record_of(0xE1E7FB6D) + 0x10, 8) + 8, inks[] = { states_at(first_record(P) + 14) + 0x340 + 0x18, states_at(first_record(P) + 15) + 0x340 + 0x18 }, legs = states_at(first_record(P) + 12) + 0x340 + 0x18;
        for (int w = 0; w < F->sets; w++) if (w != ape) {      /* the hair under his clothes, on his chest, and his tattoos are Jason's alone; Gallo has his gold teeth there, with clothes on and off */
            assert(!row(ape) && !row(w)); const uint64_t none = 0x1A49A1C5BB7DA0A2, teeth = 0xA7303526CB270B70; const int gallo = !strcmp(F->set[w].name, "Gallo");
            assert(get(fur, 8) == (!w ? 0x9BC84578FC72D48D : gallo ? teeth : none) && get(fur + 0xB8, 8) == (gallo ? teeth : none) && (!w || !memcmp(mem(fur, 32), mem(fur + 0xB8, 32), 32)));
            { uint32_t mask[3] = { 0 }; if (gallo) memcpy(mask, g_block + (TOOTH_MASK - 0xE81E200), 12);      /* some of his teeth only: the list is there, both forms lead to it, and with anybody else nothing does */
              assert(get(fur + 0x58, 8) == (gallo ? g_base + TOOTH_MASK : 0) && get(fur + 0x60, 8) == (gallo ? 0x10001 : 0) && get(fur + 0xB8 + 0x58, 8) == get(fur + 0x58, 8) && get(fur + 0xB8 + 0x60, 8) == get(fur + 0x60, 8) && get(fur + 0x38, 8) == (gallo ? 0xD23C8F39 : 0xE0622B84) && get(fur + 0xB8 + 0x38, 8) == get(fur + 0x38, 8) && get(record_of(0x76978833) + 0x1C, 8) == (gallo ? 0x003B3B3B2071BB12 : 0x00FFFFFFA7C8D8E0) && (!gallo || (mask[0] == 0x275822C4 && mask[1] == 0xC7BDEF7B && mask[2] == 0x00FCFF0E))); }
            assert(get(chest, 8) == (w ? none : 0xB28E843F9BC110AC) && NAME(inks[0], 0) == (w ? 0 : 0x210F0DB4) && NAME(inks[1], 0) == (w ? 0 : 0xACFF93AB) && NAME(states_at(first_record(P) + 16) + 0x340 + 0x18, 0) == (w ? 0 : 0x309DA724) && NAME(states_at(first_record(P) + 17) + 0x340 + 0x18, 0) == (w ? 0 : 0xB026D47E) && NAME(states_at(first_record(P) + 18) + 0x340 + 0x18, 0) == (w ? 0 : 0x0656BB29) && NAME(states_at(first_record(P) + 20) + 0x340 + 0x18, 0) == (w ? 0 : 0xF278D4DC) && NAME(legs, 1) == NAME(arms, 1));
        }
        assert(!row(11) && NAME(eyes, 0) == 0x908972CF && NAME(eyes + 0x18, 0) == 0x492C6416 && NAME(arms, 1) == 0xC91DC6D8 && NAME(brows, 0) == 0x775184B7 && NAME(brows, 1) == 0x883778BB);
        assert(!row(6) && !NAME(eyes, 0) && !NAME(eyes + 0x18, 0)); assert(!row(0) && !changed());
    }
    /* Vicki's tattoos: with her alone, and the entry is the game's own again with anybody else, off, and with hair alone. A piece that has both entries, or two names in it, is left alone */
    if (P == FACE_OF_LUCIA) for (int k = 0; k < 2; k++) {
        const uint64_t e = get(record_of(k ? 0x07D27AF3 : 0x492EEE75) + 0x30, 8) + 0x30; const uint32_t name = k ? 0x8F9BE63C : 0x7A3293F8;
#define TATTOO(key, v) (get(e, 4) == (key) && get(get(e + 0x10, 8), 4) == (v))
        playing(0); assert(TATTOO(0x3A57A0FC, 0x6D155A1B)); for (int w = 0; w < F->sets; w++) { assert(!row(2) && TATTOO(0xD9F1087B, name)); if (w != 2) assert(!row(w) && TATTOO(0x3A57A0FC, 0x6D155A1B)); }
        assert(!row(0) && !changed() && !hair_row(LH_HAIR, 3) && !changed());
        playing(0); put(e - 0x18, 0xD9F1087B, 4); keep(); assert(row(2) == -1 && !changed()); playing(0); put(e + 8, 2, 4); keep(); assert(row(2) == -1 && !changed());
    }
    /* hair and beard alone: every look with every choice of the rows, in every order, and one changed while the others stay */
    const int rows = F->sets + 1, beards = P == FACE_OF_JASON ? F->part[LH_BEARD].n : 1;
#define WANT(look, h, b) (((h) ? (h) - 1 : (look)) | (P != FACE_OF_JASON ? 0 : ((b) ? (b) - 1 : (look)) << 8))
    for (int w = 0; w < F->sets; w++) for (int h = 0; h < rows; h++) for (int b = 0; b < beards; b++) {
        const int want = WANT(w, h, b);
        for (int order = 0; order < 6; order++) {
            static const int FIRST[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 0, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 2, 1, 0 } };
            playing(0); for (int k = 0; k < 3; k++) { int what = FIRST[order][k]; if (what == 0) assert(!row(w)); else if (what == 1) assert(!hair_row(LH_HAIR, h)); else if (beards > 1) assert(!hair_row(LH_BEARD, b)); }
            assert(hair_is(P) == want && !hair_is(!P) && row_is() == w && hair_row_is(LH_HAIR) == h && (beards == 1 || hair_row_is(LH_BEARD) == b)); build(); assert(g_seen == w);
            said = 0; second(3); assert(hair_is(P) == want && !said && !notes);
        }
        /* its CHECK lines, by the names in settings.txt */
        if (h) assert(verdict == CHECK_OK && strstr(text, F->set[want & 0xFF].name));
        /* one changed, then back: the other two stay */
        for (int k = 0; k < rows; k++) {
            assert(!hair_row(LH_HAIR, k)); assert(hair_is(P) == WANT(w, k, b)); assert(!hair_row(LH_HAIR, h));
            if (k < beards && beards > 1) { assert(!hair_row(LH_BEARD, k)); assert(hair_is(P) == WANT(w, h, k)); assert(!hair_row(LH_BEARD, b)); }
            if (k < F->sets) { assert(!row(k)); assert(hair_is(P) == WANT(k, h, b)); assert(!row(w)); }
            assert(hair_is(P) == want);
        }
        /* a Leonida that is started later: the same; with another choice in settings.txt that one, with none of it everything out */
        face_new_game(); said = 0; second(3); assert(hair_is(P) == want && !said);
        if (h) { PART(LH_HAIR, h) = 0; face_new_game(); second(3); assert(hair_is(P) == WANT(w, 0, b)); PART(LH_HAIR, h) = 1; }
        for (int k = 1; k < F->sets; k++) ON(k) = 0;
        face_new_game(); second(3); assert(hair_is(P) == WANT(0, h, b) && !changed());
        memset(g_on, 0, sizeof g_on); face_new_game(); second(3); assert(!hair_is(P) && !g_hook && !changed()); g_reads = 0; second(50); assert(!g_reads);
        /* on before the start: chosen before anybody is built, and not said more than once */
        new_game(); if (w) ON(w) = 1; if (h) PART(LH_HAIR, h) = 1; if (b) PART(LH_BEARD, b) = 1;
        read_files(0); face_early(); assert(hair_is(P) == want && said == !!w + !!want); build(); assert(g_seen == w); g_play_s = 1; said = 0; second(300); assert(!said && !notes && hair_is(P) == want);
        /* off row by row leaves nothing of ours */
        assert(!hair_row(LH_HAIR, 0)); assert(hair_is(P) == WANT(w, 0, b)); if (beards > 1) assert(!hair_row(LH_BEARD, 0)); assert(hair_is(P) == BOTH(w)); assert(!row(0)); assert(!hair_is(P) && !g_hook);
    }
    /* a row alone when the hook cannot go in: the row goes back; the own one and 0 are taken; from settings.txt it is said once */
    for (int how = 0; how < 2; how++) for (int part = 0; part < LH_PARTS && F->part[part].n; part++) {
        playing(0); if (how) g_hook = -1; else g_block_fail = 1;
        assert(hair_row(part, 2) == -1 && !hair_row_is(part) && strstr(logged, "not in")); assert(!hair_row(part, 1)); assert(!hair_row(part, 0));
        PART(part, 3) = 1; face_new_game(); said = 0; second(20); assert(said == 1 && notes == 1 && strstr(told, "hair and beard") && verdict == CHECK_WRONG && !strcmp(noted, F->part[part].cfg[3]) && !changed());
        g_hook = g_block_fail = 0; second(2); assert(hair_is(P) == 2 << 8 * part && verdict == CHECK_OK && notes == 1);
        /* off, and the write is refused: the next second does it */
        playing(0); assert(!hair_row(part, 2)); g_block_fail = 1; assert(!hair_row(part, 0) && hair_is(P)); second(1); g_block_fail = 0; second(1); assert(!hair_is(P) && !g_hook);
        /* another mod takes one of the two calls, then the own hair is wanted: the other call finds nobody chosen, and CHECK is right to say so */
        for (int how2 = 0; how2 < 3; how2++) {
            playing(0); assert(!hair_row(part, 3)); g_hook = -1; g_other_code = how2 == 2; said = 0;
            if (how2 == 1) { memset(g_on, 0, sizeof g_on); PART(part, 1) = 1; face_new_game(); second(2); }      /* Leonida is started again with that choice */
            else assert(!hair_row(part, 1));
            second(2); const struct lh_box *b = (const struct lh_box *)g_block;
            assert(!b->sel[P][part] == (how2 < 2) && verdict == (how2 < 2 ? CHECK_OK : CHECK_WRONG) && !strcmp(noted, F->part[part].cfg[1]) && !notes && g_hook == -1 && said);
            if (how2 < 2) continue;
            g_hook = 1; g_other_code = 0; second(2); assert(!hair_is(P) && verdict == CHECK_OK && !g_hook);
        }
        /* with every row off nothing is said about a hook that is not ours, and it is not looked at again */
        playing(0); g_hook = -1; g_other_code = 1; face_new_game(); second(4); g_reads = said = 0; second(50); assert(!g_reads && !said && !notes);
        /* the own memory block comes later */
        playing(0); g_own = 0; g_own_pending = 1; assert(!hair_row(part, 2)); second(2); assert(verdict == CHECK_WAITS && !notes); g_own_pending = 0; second(2); assert(verdict == CHECK_WRONG && !notes); g_own = 1; second(1); assert(hair_is(P) == 1 << 8 * part && verdict == CHECK_OK);
    }
    /* a face that cannot go in: hair by its own row all the same, and the rest stays the player's; it stays when the list is only away for a moment */
    playing(0); put(number_at(0), 5, 8); assert(!hair_row(LH_HAIR, 3)); assert(row(1) == -1 && hair_is(P) == 2); ON(1) = 1; second(20); assert(hair_is(P) == 2 && notes == 1);
    playing(0); assert(!row(1)); assert(!hair_row(LH_HAIR, 3)); put(LISTS + 0x28, 0, 1); second(3); assert(hair_is(P) == WANT(1, 3, 0) && !notes); assert(!hair_row(LH_HAIR, 0)); assert(hair_is(P) == BOTH(1));

    /* broken lists: nothing written, no endless search */
    for (int bad = 0; bad < 18; bad++) {
        playing(0);
        uint64_t head = record_at(first_record(P)), s = states_at(first_record(P));
        switch (bad) {
        case 0: put(g_base + FACE_LISTS, 0x123, 8); break;
        case 1: put(g_base + FACE_LISTS - 4, 0, 4); break;
        case 2: put(g_base + FACE_LISTS - 4, 0xFFFFFFFF, 4); break;
        case 3: put(LISTS + 0x18, 7, 4); break;
        case 4: put(LISTS + 0x18, 0x80000000u, 4); break;
        case 5: put(LISTS + 0x20, 0x900000000ull, 8); break;
        case 6: put(head, 5, 4); break;                              /* the record is another piece's */
        case 7: put(head + 0xC, 0, 4); break;
        case 8: put(head + 0x10, ~0ull, 8); break;
        case 9: put(s + 0x310, 5, 4); break;                         /* no wrinkle picture */
        case 10: put(s + 0x340 + 0x18 + 8, 2, 4); break;             /* two files where one was */
        case 11: put(head + 0x38, 0xFFFF, 2); break;
        case 13: put(record_at(first_record(P) + 1) + 0xC, P == FACE_OF_JASON ? 2 : 0, 4); break;   /* an eye state is missing */
        case 14: put(record_at(first_record(P) + 4) + 0x38, 0, 2); break;                 /* the lower body has no entry */
        case 15: s = states_at(first_record(P) + 4) + 0x358;                              /* it has a tone besides, one that we know */
            put(s, 0x0D6DE047, 4); put(s + 8, 1, 4); put(s + 0x10, s + 0x58, 8); put(s + 0x58, tone_of(F->set[1].name), 4); break;
        case 16: put(states_at(first_record(P) + 4) + 0x348, 2, 4); break;               /* two classes */
        case 17: put(states_at(first_record(P) + (P == FACE_OF_JASON ? 9 : 0)) + 0x358 + 8, P == FACE_OF_JASON ? 1 : 0, 4); break;   /* a value less than there was */
        case 12: for (uint32_t g = 0; g < GROUPS_N; g++) memset(mem(TABLE + g * 0xD0, 16), 1, 16); break;   /* no free place: the search has to end */
        }
        keep(); g_reads = 0;
        assert(row(1) == -1 && !changed() && !g_writes && !g_stopped && g_reads < 300);
    }
    playing(0); g_dead = 1; assert(row(2) == -1);
    /* any row with somebody else asks for the own memory block at the start of the game, the hook is in it; the own hair and beard do not */
    new_game(); assert(!looks_need_block()); for (int part = 0; part < LH_PARTS && F->part[part].n; part++) PART(part, 1) = 1;
    assert(!looks_need_block());
    /* but they do while an earlier run's hook is in this game, and then its hair goes out */
    playing(0); assert(!hair_row(LH_HAIR, 3)); memset(g_on, 0, sizeof g_on); face_new_game(); g_own = 0; assert(looks_need_block());
    g_own_pending = 1; second(5); assert(hair_is(P) == 2); g_own = 1; g_own_pending = 0; second(2); assert(!hair_is(P) && !g_hook && !looks_need_block());
    for (int w = 1; w < F->sets; w++) { new_game(); ON(w) = 1; assert(looks_need_block()); }
    for (int part = 0; part < LH_PARTS && F->part[part].n; part++) for (int v = 2; v < F->part[part].n; v++) { new_game(); PART(part, v) = 1; assert(looks_need_block()); }
    }
    /* both rows at once: each has its own numbers, and one that cannot go in does not hold the other */
    P = FACE_OF_JASON; new_game(); read_files(0); jar_set(1); lur_set(2); g_on[cfg_index(FACES[FACE_OF_JASON].cfg[1])] = g_on[cfg_index(FACES[FACE_OF_LUCIA].cfg[2])] = 1;
    build(); assert(g_seen == 1); P = FACE_OF_LUCIA; build(); assert(g_seen == 2 && hair_is(FACE_OF_JASON) == 0x101 && hair_is(FACE_OF_LUCIA) == 2);
    lur_set(0); assert(hair_is(FACE_OF_JASON) == 0x101 && !hair_is(FACE_OF_LUCIA)); lur_set(2);
    /* in play one of them is looked at in a second, never both */
    int one[2]; g_play_s = 1; second(5); for (int w = 0; w < 2; w++) { g_reads = 0; face_check(w); one[w] = g_reads; }
    for (int i = 0, was = 0; i < 10; i++, was = g_reads) { g_reads = 0; second(1); assert((g_reads == one[0] || g_reads == one[1]) && g_reads != was); }
    own_numbers(); second(2); P = FACE_OF_JASON; build(); assert(g_seen == 1); P = FACE_OF_LUCIA; build(); assert(g_seen == 2);
    /* the game closes at the first one's write: the other one is not looked at any more */
    /* it closed during the look at the faces: the hair's writes ask before each of them */
    for (int off = 0; off < 2; off++) { int w = g_writes; g_closed = 1; hair_put(FACE_OF_JASON, off ? (int[]){ 0, 0 } : (int[]){ 3, 2 }); assert(g_writes == w && g_own_gone); g_closed = g_own_gone = 0; }
    own_numbers(); g_play_s = 0; g_closes = 1; face_early(); assert(g_own_gone); g_closes = g_own_gone = 0;
    own_numbers(); put(number_of(FACE_OF_JASON, 0), 5, 8); g_play_s = 1; second(20); build(); assert(g_seen == 2 && notes == 1 && strstr(told, "Jason's look"));
    puts("Jason's Look and Lucia's Look tests passed");
    return 0;
}
