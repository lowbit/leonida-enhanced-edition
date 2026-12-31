/* needs: HAS_WORLD */
/* The walk of a look (looks_walk.h), in the made-up game of test_faces.c and test_looks_body.c with the movement files beside it, and with what the game does with them: the
   loading list it keeps for a motion, filled with the numbers that stand there when somebody first asks, emptied at the end of a session and thrown away when nobody has used it
   for 10 seconds. The numbers of each person are compared with
   WITNESS, which was read from the game's files on another way (name, archetype, its everyday motions). With single walks switched off in walk_numbers.h the tests stay right. */
#define WITH_WALK
#define MEM_PARTS 11
#pragma GCC diagnostic ignored "-Wunused-function"
#include "test_looks_body.c"

#if !LOOKS_WALK
static void walk_memory(void) {}
static void walk_files(void) {}
int main(void) {
    for (P = 0; P < FACE_PLAYERS; P++) for (int w = 1; w < F->sets; w++) { playing(0); assert(!row(w) && !walk_of(P, w)); second(20); assert(verdict == CHECK_OK && !strstr(text, "walk")); assert(!row(0) && !changed()); second(9); g_reads = 0; second(50); assert(!g_reads); }
    puts("the walk is not in this build"); return 0;
}
#else
/* walk and idle of each person: set of clips, the clip in it, and the set's file (gameplay@locomotion@...). 0 = the game has none for this name */
static const struct { const char *name; struct { uint32_t set, clip; const char *file; } of[2]; } WITNESS_WALK[] = {
    { "Cal", { { 0xCFBEF7ADu, 0xCF1168B0u, "male_character@cal@normal@standing" }, { 0xCFBEF7ADu, 0x71C21326u, "male_character@cal@normal@standing" } } },
    { "Brian", { { 0x0B1E4B40u, 0xCF1168B0u, "male_character@brian@normal@standing" }, { 0x01C77CCDu, 0x71C21326u, "male_generic@normal@standing@idle" } } },
    { "Raul", { { 0x191836D9u, 0xCF1168B0u, "male_character@raul@normal@standing" }, { 0x191836D9u, 0x71C21326u, "male_character@raul@normal@standing" } } },
    { "Donnie", { { 0x99379FB7u, 0x83504C9Cu, "male_type@tweaker@standing@walk" }, { 0x7C3BDF2Bu, 0x71C21326u, "male_type@tweaker@standing" } } },
    { "Dre'Quan", { { 0x87B75500u, 0xCF1168B0u, "male_character@drequan@normal@standing" }, { 0x87B75500u, 0x71C21326u, "male_character@drequan@normal@standing" } } },
    { "Boobie", { { 0x0706DC03u, 0xCF1168B0u, "male_character@boobie_ike@normal@standing" }, { 0x0706DC03u, 0x71C21326u, "male_character@boobie_ike@normal@standing" } } },
    { "Skunk Ape", { { 0x77284A1Du, 0x83504C9Cu, "male_character@mister_mangrove@walk" }, { 0, 0, NULL } } },
    { "Gallo", { { 0x80822F7Fu, 0xCF1168B0u, "male_character@giorgio@normal" }, { 0xAA74B96Cu, 0x71C21326u, "male_, the rest of the name is not known: beside his walk in 3971D7D1" } } },
    { "Todd", { { 0x0768E2A6u, 0xCF1168B0u, "male_type@body_type@heavy@normal@standing@walk" }, { 0xD5F538A1u, 0x71C21326u, "male_type@body_type@heavy@normal@standing" } } },
    { "Andrea", { { 0x5EFA1030u, 0xCF1168B0u, "female_type@ambient@08@normal@standing@walk" }, { 0x47F9BDC8u, 0x71C21326u, "female_type@ambient@08@normal@standing" } } },
    { "Roxy", { { 0x3095160Bu, 0xCF1168B0u, "female_type@hotel_population@sugarbaby@var_01@normal@standing" }, { 0xB914BE8Fu, 0x71C21326u, "female_type@hotel_population@young_sexy@var_01@normal@standing" } } },
    { "Bae-Luxe", { { 0xB914BE8Fu, 0xCF1168B0u, "female_type@hotel_population@young_sexy@var_01@normal@standing" }, { 0x40BE4BDDu, 0x71C21326u, "female_type@hotel_population@young_sexy@var_02@normal@standing" } } },
};
/* the motions of the two: whose, collection, motion, an idle, has foot positions, set, clip. The last four are the ones that stay out: passers-by use them too, or they are half of a mix */
static const struct { int who; uint32_t collection, motion; int idle, feet; uint32_t set, clip; } MOTION[] = {
    { 0, 0x5EF95725u, 0x68F2781Bu, 0, 1, 0x0654165Au, 0xCF1168B0u },      /* jason@normal@standing@walk */
    { 0, 0x5935028Bu, 0x68F2781Bu, 0, 0, 0xFBF865CDu, 0xCF1168B0u },      /* jason@relaxed@standing@unfocused@walk */
    { 0, 0x5EF95725u, 0x71C21326u, 1, 0, 0x31532DCEu, 0x71C21326u },      /* jason@normal@standing@idle */
    { 0, 0x5935028Bu, 0x71C21326u, 1, 0, 0xBA7EEE22u, 0x71C21326u },      /* jason@relaxed@standing@unfocused@idle */
    { 1, 0x83FDD314u, 0x68F2781Bu, 0, 1, 0xD10BE25Au, 0xCF1168B0u },      /* lucia@normal@standing@walk */
    { 1, 0x196E15B1u, 0x68F2781Bu, 0, 0, 0xF8AA061Au, 0xCF1168B0u },      /* lucia@relaxed@standing@walk */
    { 1, 0x83FDD314u, 0x71C21326u, 1, 0, 0x214CE0F5u, 0x71C21326u },      /* lucia@normal@standing@idle */
    { 0, 0x5EF95725u, 0xD3D625E3u, 0, 0, 0x0654165Au, 0xCF1168B0u }, { 0, 0x5EF95725u, 0x17585A87u, 0, 0, 0x0654165Au, 0xCF1168B0u },
    { 0, 0xB52A33ADu, 0x970EFB1Au, 0, 0, 0x0654165Au, 0xCF1168B0u }, { 1, 0x83FDD314u, 0x7D399112u, 0, 0, 0xD10BE25Au, 0xCF1168B0u },
};
enum { MOTIONS = (int)(sizeof MOTION / sizeof *MOTION), WRITTEN = 7, LISTED = 700 };
static const uint64_t MOVE = 0x26000000, OBJECT = MOVE + 0x100, ROOT = MOVE + 0x200, MANAGER = MOVE + 0x300, COLLECTIONS = MOVE + 0x400, INNER = MOVE + 0x800, LOADING = MOVE + 0x5000;
static uint64_t motion_at(int k) { return MOVE + 0x1000 + 0x200 * (uint64_t)k; }
static uint64_t foot_at(int k, int foot) { return MOVE + 0x3000 + 0x200 * (uint64_t)k + 0x30 * (uint64_t)foot; }
static uint64_t mix_at(int k, int foot) { return MOVE + 0x4600 + 0x40 * (uint64_t)(k * 2 + foot / 4); }      /* what foot position 2 or 4 is mixed from: set and clip there, in the other order */
static uint64_t moves_at(int k) { return motion_at(k) + 0x100; }      /* {array, how many}, and the array of two behind it */
static uint64_t list_at(int i) { return LOADING + 0x20 * (uint64_t)i; }
/* what is in the lists: 0x50 bytes each, 8 counts of who asks for the clips at +8, how many parts at +0x1C, the parts at +0x20. A part: filled at +0x30. The upkeep's own list behind them */
static const uint64_t POOL = 0x27000000, WORK = POOL + 0x10000;
static uint64_t in_list(int i) { return POOL + 0x100 + 0x50 * (uint64_t)i; }
static uint64_t part_at(int k, int n) { return POOL + 0xE000 + 0x80 * (uint64_t)k + 0x40 * (uint64_t)n; }
static void table_add(uint64_t table, uint32_t room, uint64_t size, uint32_t key, uint64_t *slot) {      /* as the game's: from its number on, the first free one */
    for (uint32_t i = key & (room - 1);; i = (i + 1) & (room - 1)) if (!get(table + i * size, 4)) { put(*slot = table + i * size, key, 4); return; }
}
static void walk_memory(void) { g_mem[7].at = (g_base + WALK_POOL) & ~0xFFFull; g_mem[8].at = MOVE; g_mem[9].at = POOL; g_mem[10].at = (g_base + PLAYER_PED) & ~0xFFFull; }
static struct { int uses, left, entry, known, filled; uint64_t numbers; } g_list[MOTIONS];      /* the loading list of each motion: how many use it, seconds until it goes, its place, is it filled, and from what */
static void walk_files(void) {
    uint64_t slot, inner; uint32_t have[8]; int n = 0;
    memset(mem(MOVE, 0x5000), 0, 0x5000); memset(g_list, 0, sizeof g_list); put(g_base + PLAYER_PED, 0x5000, 8);
    put(g_base + WALK_MOTIONS, OBJECT, 8); put(OBJECT + 0x10, ROOT, 8); put(OBJECT + 0x88, 2, 1);
    put(ROOT, 16, 4); put(ROOT + 8, COLLECTIONS, 8);
    table_add(COLLECTIONS, 16, 0x20, 0x11111115u, &slot); table_add(COLLECTIONS, 16, 0x20, 0x11111116u, &slot);      /* others stand where Jason's should */
    for (int k = 0; k < MOTIONS; k++) {
        int c = 0; while (c < n && have[c] != MOTION[k].collection) c++;
        inner = INNER + 0x80 * (uint64_t)c;
        if (c == n) { have[n++] = MOTION[k].collection; table_add(COLLECTIONS, 16, 0x20, MOTION[k].collection, &slot); put(slot + 0x10, 8, 4); put(slot + 0x18, inner, 8); table_add(inner, 8, 0x10, 0x2222222Bu, &slot); }
        table_add(inner, 8, 0x10, MOTION[k].motion, &slot); put(slot + 8, motion_at(k), 8);
        const uint64_t m = motion_at(k);
        put(m + 8, MOTION[k].motion, 4); put(m + 0xC, MOTION[k].collection, 4); put(m + 0x58, MOTION[k].set, 4); put(m + 0x5C, MOTION[k].clip, 4);
        if (MOTION[k].feet) {
            put(m + 0x60, foot_at(k, 0), 8);
            for (int f = 2; f < 6; f++) {
                put(foot_at(k, f) + 4, f % 2 ? 0xB752E13Eu + (uint32_t)f : MOTION[k].set, 4); put(foot_at(k, f) + 8, f % 2 ? 0x7E128ECFu : MOTION[k].clip, 4);
                if (f % 2) continue;
                put(foot_at(k, f) + 0x20, mix_at(k, f), 8); put(mix_at(k, f) + 0x20, mix_at(k, f) + 0x28, 8); put(mix_at(k, f) + 0x30, MOTION[k].clip, 4); put(mix_at(k, f) + 0x34, MOTION[k].set, 4);
            }
        }
        if (MOTION[k].idle) { put(m + 0x88, moves_at(k), 8); put(moves_at(k), moves_at(k) + 0x20, 8); put(moves_at(k) + 8, 2, 2); put(moves_at(k) + 0x38, 0xB01489ABu, 4); }
    }
    put(g_base + WALK_LISTS, MANAGER, 8); put(MANAGER + 0x48, LISTED, 4); put(MANAGER + 0x4C, LISTED, 4); put(MANAGER + 0x50, LOADING, 8); memset(mem(LOADING, 0x20 * LISTED), 0, 0x20 * LISTED);
    memset(mem(POOL, 0x11000), 0, 0x11000); put(g_base + WALK_POOL, POOL, 8); put(POOL, POOL + 0x100, 8); put(POOL + 8, 0x50, 4); put(POOL + 0xC, LISTED, 4); put(MANAGER + 0x70, WORK, 8);
    for (int i = 0; i < LISTED - 50; i += 3) { put(list_at(i), 0x30000000u + 0x40 * (uint64_t)i, 8); put(list_at(i) + 8, 0xCF5665ACu, 4); }      /* those of other persons */
}

/* ---- the game walks with it (0x149B910): what it takes for a motion on a foot position, -1 = none; and all that a loading list is made from */
static uint64_t taken(int k, int foot) {
    const uint64_t m = motion_at(k), f = foot >= 0 && get(m + 0x60, 8) ? get(m + 0x60, 8) + 0x30 * (uint64_t)foot : 0;
    return f && get(f + 4, 4) && get(f + 8, 4) ? get(f + 4, 4) | get(f + 8, 4) << 32 : get(m + 0x58, 4) | get(m + 0x5C, 4) << 32;
}
static uint64_t mixed(int k, int foot) { const uint64_t q = get(get(get(motion_at(k) + 0x60, 8) + 0x30 * (uint64_t)foot + 0x20, 8) + 0x20, 8); return get(q + 0xC, 4) | get(q + 8, 4) << 32; }
static uint64_t all_of(int k) {
    uint64_t sum = 0xcbf29ce484222325ull;
    for (int f = -1; f < 6; f++) sum = (sum ^ taken(k, f)) * 0x100000001b3ull;
    if (MOTION[k].feet) for (int f = 2; f < 6; f += 2) sum = (sum ^ mixed(k, f)) * 0x100000001b3ull;
    return sum;
}
static int walks_as(int who, int set) {
    const char *name = FACES[who].set[set].name; size_t w = 0; int on = 0;
    for (size_t i = 0; i < sizeof WALKS / sizeof *WALKS; i++) if (set && !strcmp(WALKS[i].name, name)) on = WALKS[i].on;
    while (w < sizeof WITNESS_WALK / sizeof *WITNESS_WALK && strcmp(WITNESS_WALK[w].name, name)) w++;
    if (w == sizeof WITNESS_WALK / sizeof *WITNESS_WALK) { assert(!on); w = 0; }
    for (int k = 0; k < MOTIONS; k++) {
        uint64_t want = MOTION[k].set | (uint64_t)MOTION[k].clip << 32;
        if (MOTION[k].who != who) continue;
        if (k < WRITTEN && on && WITNESS_WALK[w].of[MOTION[k].idle].set && !(MOTION[k].idle && !strcmp(name, "Brian"))) want = WITNESS_WALK[w].of[MOTION[k].idle].set | (uint64_t)WITNESS_WALK[w].of[MOTION[k].idle].clip << 32;
        for (int f = -1; f < 6; f++) if (taken(k, f) != (MOTION[k].feet && (f == 3 || f == 5) ? (0xB752E13Eu + (uint32_t)f) | 0x7E128ECFull << 32 : want)) return 0;
        if (MOTION[k].feet) for (int f = 2; f < 6; f += 2) if (mixed(k, f) != want) return 0;
    }
    return 1;
}
static void fill_list(int k, int filled) { g_list[k].filled = filled; for (int n = 0; n < 2; n++) put(part_at(k, n) + 0x30, (uint64_t)filled, 1); }
static void counted(int k, int by) { const uint64_t at = in_list(g_list[k].entry) + 8 + 2 * (uint64_t)(k % 8); put(at, get(at, 2) + (uint64_t)by, 2); }
static void list_make(int k) {            /* as when a group is prepared: there, but nobody has asked for its clips */
    const int i = LISTED - 1 - k;
    if (g_list[k].known) return;
    g_list[k].known = 1; g_list[k].entry = i; g_list[k].left = 10; put(list_at(i), k % 2 && MOTION[k].idle ? moves_at(k) + 0x20 + 0x50 : motion_at(k), 8);
    put(in_list(i) + 0x18, 4, 4); put(in_list(i) + 0x1C, 2, 4); put(in_list(i) + 0x20, in_list(i) + 0x28, 8); for (int n = 0; n < 2; n++) put(in_list(i) + 0x28 + 8 * (uint64_t)n, part_at(k, n), 8);
    fill_list(k, 0);
}
static void list_drop(int k) { put(list_at(g_list[k].entry), 0, 8); memset(mem(in_list(g_list[k].entry), 0x50), 0, 0x50); memset(mem(part_at(k, 0), 0x80), 0, 0x80); memset(&g_list[k], 0, sizeof g_list[k]); }
/* Somebody begins to use a motion. A list that is filled is taken as it is: the numbers must be the ones it was filled from, else clips are played that nobody has asked for */
static void use(int k) {
    list_make(k); counted(k, 1);
    if (!g_list[k].filled) { g_list[k].numbers = all_of(k); fill_list(k, 1); }
    assert(g_list[k].numbers == all_of(k)); g_list[k].uses++; g_list[k].left = 10;
}
static void rest(int k) { assert(g_list[k].uses-- > 0); counted(k, -1); }
static int g_clock_stands;                /* the game's clock does not go on in a load */
static void game_second(void) {
    for (int k = 0; k < MOTIONS; k++) {
        if (!g_list[k].known) continue;
        assert(!g_list[k].filled || g_list[k].numbers == all_of(k));      /* and never changed under it */
        if (!g_clock_stands && !g_list[k].uses && !g_list[k].left--) list_drop(k);
    }
    second(1);
}
static void seconds(int n) { while (n--) game_second(); }
static void session_ends(void) { for (int k = 0; k < MOTIONS; k++) { while (g_list[k].uses) rest(k); if (g_list[k].known) fill_list(k, 0); } }      /* a load: everybody is gone, the lists stay, empty */
static int own_motion(int who, int i) { int k = 0; while (MOTION[k].who != who || i--) k++; return k; }
static int walk_numbers(int who, int from, int to) { int d = 0; for (int i = 0; i < 2 * WALK_LEAD[who].n; i++) d += walk_number(who, walk_of(who, from), i) != walk_number(who, walk_of(who, to), i); return d; }
static void between_use(void) { use(own_motion(P, 0)); }
static void between_set(void) { put(motion_at(own_motion(P, 1)) + 0x58, 0x77777777, 4); }
static void walk_own(void) {              /* the game reads its movement files again */
    for (int k = 0; k < MOTIONS; k++) {
        put(motion_at(k) + 0x58, MOTION[k].set, 4); put(motion_at(k) + 0x5C, MOTION[k].clip, 4);
        if (MOTION[k].feet) for (int f = 2; f < 6; f += 2) { put(foot_at(k, f) + 4, MOTION[k].set, 4); put(foot_at(k, f) + 8, MOTION[k].clip, 4); put(mix_at(k, f) + 0x30, MOTION[k].clip, 4); put(mix_at(k, f) + 0x34, MOTION[k].set, 4); }
    }
}
static uint64_t spot(int who, int i) { static struct walk_seen s; assert(!walk_look(who, &s) && i < s.n); return s.at[i]; }

int main(void) {
    /* a line for every face and none too many; the numbers are the game's own for that person, and nobody has a passer-by's */
    size_t lines = 0;
    for (P = 0; P < FACE_PLAYERS; P++) for (int w = 1; w < F->sets; w++) {
        const struct walk *l = NULL; size_t k = 0;
        for (size_t i = 0; i < sizeof WALKS / sizeof *WALKS; i++) if (!strcmp(WALKS[i].name, F->set[w].name)) { assert(!l); l = &WALKS[i]; lines++; }
        assert(l && (l->on == 0 || l->on == 1));
        while (k < sizeof WITNESS_WALK / sizeof *WITNESS_WALK && strcmp(WITNESS_WALK[k].name, F->set[w].name)) k++;
        if (k == sizeof WITNESS_WALK / sizeof *WITNESS_WALK) { assert(!l->on && !l->of[0][0] && !l->of[1][0]); continue; }
        for (int i = 0; i < 2; i++) {
            const char *file = WITNESS_WALK[k].of[i].file;
            assert(!l->of[i][0] == !l->of[i][1] && !(file && strncmp(file, P == FACE_OF_LUCIA ? "female_" : "male_", 5)));
            if (l->of[i][0]) assert(l->of[i][0] == WITNESS_WALK[k].of[i].set && l->of[i][1] == WITNESS_WALK[k].of[i].clip); else assert(i && (!file || strstr(file, "generic")));
        }
    }
    assert(lines == sizeof WALKS / sizeof *WALKS);

    for (P = 0; P < FACE_PLAYERS; P++) {
    const int all = 2 * WALK_LEAD[P].n;
    playing(0); assert(walks_as(P, 0) && walks_as(!P, 0)); g_reads = 0; second(100); assert(!g_reads && !changed());      /* off: nothing is read once it was looked at */
    for (int w = 1; w < F->sets; w++) {
        const int has = walk_of(P, w) != NULL, stand = own_motion(P, 2);
        /* on before the start: in before the game makes the first list, also when the movement files come last */
        new_game(); ON(w) = 1; read_files(0); put(OBJECT + 0x88, 0, 1); face_early(); assert(walks_as(P, 0) && verdict == CHECK_WAITS); put(OBJECT + 0x88, 4, 1); face_early(); assert(walks_as(P, w) && verdict == CHECK_OK && !strstr(text, "the walk too") == !has);
        use(stand); g_play_s = 1; g_writes = said = 0; seconds(300); assert(!g_writes && !said && !notes && walks_as(!P, 0));
        /* switched while he stands: the one in use stays, that is no fault, and is said once in the log; ten seconds after the last use the new one is in. Off the same */
        for (int o = 0; o < F->sets; o++) {
            playing(0); assert(!row(w) && walks_as(P, w) && walks_as(!P, 0)); use(stand); seconds(3); said = 0;
            assert(!row(o)); const int wait = walk_numbers(P, w, o) != 0; assert(walks_as(P, w) && !strstr(logged, "waits for a load") == !wait); said = 0;
            seconds(40); assert(walks_as(P, w) && !said && !notes && (!o || verdict == (wait ? CHECK_WAITS : CHECK_OK)) && (!o || !strstr(text, "not yet the walk") == !wait) && !strstr(off_text[P], "off, but not yet the walk") == (o || !wait));
            rest(stand); seconds(8); assert(walks_as(P, w)); use(stand); seconds(30); assert(walks_as(P, w)); rest(stand); seconds(15);      /* a short break is not enough */
            assert(walks_as(P, o) && walks_as(!P, 0) && !off_text[P][0] && (!o || (verdict == CHECK_OK && !strstr(text, "the walk too") == !walk_of(P, o)))); use(stand); seconds(5); rest(stand); seconds(15);
            assert(!row(0) && walks_as(P, 0)); seconds(9); g_reads = 0; seconds(30); assert(!changed() && !g_reads);
        }
        /* a load, with the game's clock standing still: the lists stay, but empty. The walk is in as soon as there is no player, without a look at the face, and the lead is made with it */
        for (int o = 0; has && o < 2; o++) for (int player = 0; player < 2; player++) {
            playing(0); if (o) assert(!row(w));
            for (int k = 0; k < WRITTEN; k++) use(k);
            row(o ? 0 : w); g_clock_stands = 1; seconds(30); g_reads = 0; for (int i = 0; i < 40; i++) face_early();
            assert(g_reads == 40);      /* with a player only one read each time: is he there */
            assert(walks_as(P, o ? w : 0)); session_ends(); if (!player) put(g_base + PLAYER_PED, 0, 8);
            if (player) seconds(2); else face_early();
            assert(walks_as(P, o ? 0 : w) && !g_face[P].walk_waits); for (int k = 0; k < WRITTEN; k++) use(k);
            seconds(20); assert(!off_text[P][0] && (o || (verdict == CHECK_OK && strstr(text, "the walk too")))); g_clock_stands = 0;
        }
        /* any of the motions in use is enough, also by a passer-by, and one of an idle's small movements; the ones that stay out do not count, nor does the other lead */
        for (int k = 0; k < MOTIONS; k++) { playing(0); use(k); assert(walk_put(P, w) == (!has ? 0 : k < WRITTEN && MOTION[k].who == P ? WALK_LATER : 1)); assert(!g_stopped); }
        playing(0); put(MANAGER + 0x58, 0x1000000, 4); assert(walk_put(P, w) == (has ? WALK_LATER : 0) && !g_writes); put(MANAGER + 0x58, 3, 4); assert(walk_put(P, w) == has);
        if (!has) continue;
        /* a list that is there: filled and nobody uses it, empty but somebody has just counted himself in, one of its parts still filled, or in the upkeep's list, first, last and in the middle:
           the upkeep has read the sets and not yet said so. Empty and none of that: written, and the next one reads our numbers */
        for (int k = 0; k < WRITTEN; k++) if (MOTION[k].who == P) for (int how = 0; how < 8; how++) {
            playing(0); list_make(k); const int i = g_list[k].entry;
            if (how == 0) { use(k); rest(k); } else if (how < 3) put(in_list(i) + (how == 1 ? 8 : 0x16), 1, 2); else if (how == 3) put(part_at(k, 1) + 0x30, 1, 1);
            else if (how < 7) { put(MANAGER + 0x78, 600, 2); put(WORK + (how == 4 ? 0 : how == 5 ? 2 * 599 : 2 * 300), (uint64_t)i, 2); } else { put(MANAGER + 0x78, 600, 2); put(WORK + 2 * 600, (uint64_t)i, 2); put(WORK, (uint64_t)i - 1, 2); }
            assert(walk_put(P, w) == (how < 7 ? WALK_LATER : 1) && walks_as(P, how < 7 ? 0 : w)); if (how == 7) { use(k); assert(g_list[k].numbers == all_of(k)); }
        }
        /* what is in the list is not as it should be */
        for (int bad = 0; bad < 9; bad++) {
            playing(0); list_make(stand); const uint64_t l = in_list(g_list[stand].entry);
            switch (bad) {
            case 0: put(g_base + WALK_POOL, 0, 8); break;
            case 1: put(POOL, 0, 8); break;
            case 2: put(POOL + 8, 8, 4); break;
            case 3: put(POOL + 0xC, 5, 4); break;
            case 4: put(l + 0x1C, 0, 4); break;
            case 5: put(l + 0x1C, 9, 4); break;
            case 6: put(l + 0x20, 0, 8); break;
            case 7: put(l + 0x30, 0x0002000100020001ull, 8); break;      /* handles, no parts: a list of a group */
            case 8: put(MANAGER + 0x70, 0, 8); put(MANAGER + 0x78, 1, 2); break;
            }
            keep(); g_walk_why[0] = 0; assert(walk_put(P, w) == -1 && !changed() && !g_writes && !g_stopped && strstr(g_walk_why, "loading list"));
        }
        /* the movement files are read again with the walk in: it comes back within a few looks, at once when the pieces were read again too */
        playing(0); assert(!row(w)); seconds(10); walk_own(); assert(walks_as(P, 0)); seconds(BODY_REST + 1); assert(walks_as(P, w));
        for (int phase = 0; phase < BODY_REST; phase++) {
            playing(0); assert(!row(w)); seconds(10 + phase); walk_own(); own_numbers(); body_own(); seconds(1); assert(walks_as(P, w));
            /* and a switch is looked at in the next second, whatever the walk before was */
            playing(0); assert(!row(w)); seconds(10 + phase); use(stand); assert(!row(w % (F->sets - 1) + 1)); seconds(1); assert(!strstr(text, "the walk too") && verdict == (walk_numbers(P, w, w % (F->sets - 1) + 1) ? CHECK_WAITS : CHECK_OK));
        }
        /* loaded late into a game that runs: said once */
        playing(0); use(stand); face_new_game(); ON(w) = 1; g_play_s = 0; for (int i = 0; i < 20; i++) face_early(); assert(walks_as(P, 0)); g_play_s = 1; logged[0] = 0; second(3); assert(strstr(logged, "waits for a load")); logged[0] = 0; second(30); assert(!logged[0]);
        /* the last entry, the first one, the addresses right beside: before the first and after the last small movement */
        for (int i = 0; i < LISTED; i += 233) { playing(0); put(list_at(i), motion_at(own_motion(P, 0)), 8); memcpy(mem(in_list(i), 0x50), mem(in_list(LISTED - 1), 0x50), 0x50); put(in_list(i) + 8, 1, 2); put(in_list(i) + 0x1C, 1, 4); put(in_list(i) + 0x20, in_list(i) + 0x28, 8); put(in_list(i) + 0x28, part_at(0, 0), 8); assert(walk_put(P, w) == WALK_LATER && !g_writes); }
        playing(0); put(list_at(1), moves_at(stand) + 0x20 + 0xA0, 8); put(list_at(2), moves_at(stand) + 0x1F, 8); put(list_at(4), motion_at(own_motion(P, 0)) + 0x20, 8); assert(walk_put(P, w) == 1 && walks_as(P, w));
        /* Leonida is started again: off, or with another look */
        playing(0); row(w); use(stand); face_new_game(); ON(w) = 0; seconds(30); assert(walks_as(P, w)); rest(stand); seconds(15); assert(walks_as(P, 0) && !changed());
        /* a write that fails, each of them, in, to another one and out: refused, half of it arrives, refused from then on */
        const int o = w % (F->sets - 1) + 1, way[3][2] = { { 0, w }, { w, o }, { w, 0 } };
        for (int k = 0; k < 3; k++) for (int how = 0; how < 3; how++) for (int n = 1, most = walk_numbers(P, way[k][0], way[k][1]); n <= most; n++) {
            const int from = way[k][0], to = way[k][1]; static uint8_t start[sizeof g_mem];
            playing(0); if (from) row(from); memcpy(start, g_mem, sizeof g_mem); g_writes = 0; g_fail_at = n; g_fail_how = how;
            assert(walk_put(P, to) == FACE_REFUSED && !g_stopped && (how == 2 ? n == 1 || strstr(logged, "NOT put back") : !memcmp(start, g_mem, sizeof g_mem)));
            g_fail_at = 0; assert(walk_put(P, to) == 1 && walks_as(P, to) && !walk_put(P, to)); assert(walk_put(P, 0) >= 0 && walks_as(P, 0));
        }
        /* it cannot be stopped; it closes before the look, before the first write and in the middle: nothing is written any more, also not back */
        const int most = walk_numbers(P, 0, w);
        playing(0); g_no_stop = 1; assert(walk_put(P, w) == FACE_REFUSED && !changed());
        playing(0); g_closed = 1; g_reads = 0; assert(walk_put(P, w) == FACE_REFUSED && !g_reads);
        playing(0); g_between = between_closes; assert(walk_put(P, w) == FACE_REFUSED && !changed() && !g_writes && !g_stopped);
        for (int n = 1; n <= most; n++) for (int how = 0; how < 2; how++) {
            playing(0); g_close_at = n; if (how) { g_fail_at = n; g_fail_how = 2; }
            const int r = walk_put(P, w); assert(!g_stopped && (r == 1 ? !how && g_writes == most : r == FACE_REFUSED && g_own_gone && (how ? g_writes == n : g_writes - n < 16)));
        }
        /* somebody begins to walk between our look and the stop, or a number changes */
        playing(0); g_between = between_use; assert(walk_put(P, w) == WALK_LATER && !g_writes && !g_stopped && walks_as(P, 0));
        playing(0); g_between = between_set; assert(walk_put(P, w) == -1 && !g_writes && !g_stopped);
    }
    int w = 1; while (!walk_numbers(P, 0, w)) w++;
    /* a number nobody knows, in each place: the walk is left alone, all of it; the rest of the look goes in. Said once in the log and in CHECK, never on the screen. Off is taken */
    for (int i = 0; i < all; i++) {
        playing(0); const uint64_t at = spot(P, i); const uint32_t was = (uint32_t)get(at, 4); put(at, 0x01234567, 4); keep();
        assert(walk_put(P, w) == -1 && !changed() && !g_writes && strstr(g_walk_why, "01234567")); assert(!row(w) && wears(P, w)); said = 0; second(30);
        assert(get(at, 4) == 0x01234567 && said == 1 && strstr(logged, "01234567") && verdict == CHECK_WRONG && strstr(text, "not the walk") && !notes);
        assert(!row(0) && !changed() && strstr(logged, "off, but the walk was not changed")); second(10); g_reads = said = 0; second(50); assert(!g_reads && !said && !changed());
        put(at, was, 4); assert(!row(w) && walks_as(P, w)); put(at, 0x01234567, 4); keep(); g_writes = 0; assert(walk_put(P, 0) == -1 && !changed() && !g_writes);
    }
    /* a mix of two walks, as a Leonida leaves that was ended between two writes: mended, on and off */
    for (int i = 1; i < all; i++) for (int off = 0; off < 2; off++) {
        playing(0); uint64_t at[2 * WALK_SPOTS]; for (int k = 0; k < all; k++) at[k] = spot(P, k);
        for (int k = 0; k < i; k++) put(at[k], walk_number(P, walk_of(P, w), k), 4);
        ON(w) = !off; face_new_game(); second(3); assert(walks_as(P, off ? 0 : w)); if (off) assert(!changed());
    }
    /* lists that are not as they should be: nothing written, the search ends, and why is said */
    for (int bad = 0; bad < 22; bad++) {
        playing(0); const uint64_t m = motion_at(own_motion(P, 0)), idle = motion_at(own_motion(P, 2));
        switch (bad) {
        case 0: put(g_base + WALK_MOTIONS, 0, 8); break;
        case 1: put(g_base + WALK_MOTIONS, 0x900000000ull, 8); break;
        case 2: put(OBJECT + 0x88, 0, 1); break;
        case 3: put(OBJECT + 0x10, 0, 8); break;
        case 4: put(ROOT, 15, 4); break;
        case 5: put(ROOT, 0x80000000u, 4); break;
        case 6: put(ROOT + 8, ~0ull, 8); break;
        case 7: for (uint32_t i = 0; i < 16; i++) put(COLLECTIONS + 0x20 * i, 0x33333333, 4); break;      /* no free place */
        case 8: put(m + 8, 5, 4); break;
        case 9: put(m + 0xC, 5, 4); break;
        case 10: put(m + 0x60, 0, 8); break;
        case 11: put(m + 0x60, 0x900000000ull, 8); break;
        case 12: put(foot_at(own_motion(P, 0), 4) + 0x20, 0, 8); break;
        case 13: put(mix_at(own_motion(P, 0), 2) + 0x20, 0, 8); break;
        case 14: put(idle + 0x88, 0x900000000ull, 8); break;
        case 15: put(moves_at(own_motion(P, 2)), 0, 8); break;
        case 16: put(g_base + WALK_LISTS, 0, 8); break;
        case 17: put(MANAGER + 0x4C, 0, 4); break;
        case 18: put(MANAGER + 0x4C, 0x10000, 4); break;
        case 19: put(MANAGER + 0x50, 0, 8); break;
        case 20: put(MANAGER + 0x50, 0x900000000ull, 8); break;
        case 21: put(MANAGER + 0x4C, 0xFFFE, 4); break;     /* it does not end where the memory does */
        }
        keep(); g_reads = g_writes = 0; g_walk_why[0] = 0; assert(walk_put(P, w) == -1 && !changed() && !g_writes && !g_stopped && g_reads < 300 && g_walk_why[0]);
    }
    /* hair and beard alone leave the walk as it is */
    playing(0); assert(!hair_row(LH_HAIR, 3) && !changed() && walks_as(P, 0));
    int most = 0; for (int a = 0; a < F->sets; a++) for (int b = 0; b < F->sets; b++) if (walk_numbers(P, a, b) > most) most = walk_numbers(P, a, b);
    playing(0); g_reads = 0; assert(!walk_put(P, 0)); int look = g_reads; use(own_motion(P, 0)); g_reads = 0; assert(walk_put(P, w) == WALK_LATER); int wait = g_reads; rest(own_motion(P, 0)); seconds(14); g_reads = 0; assert(walk_put(P, w) == 1);
    printf("%s: %d numbers, a look %d reads, while it waits %d with %d lists, a switch %d; at most %d writes\n", F->who, all, look, wait, LISTED, g_reads, most);
    }

    /* a long game: both walk, stand, drive, are loaded and switched as it comes. use() and game_second() find a set that changes under a list */
    uint32_t r = 12345; int in = 0; P = 0; playing(0);
    for (int t = 0; t < 40000; t++) {
        r = r * 1103515245u + 12345u; const uint32_t dice = r >> 16 & 0x7FFF; const int k = (int)(dice % WRITTEN), who = (int)(dice / 7 % 2);
        if (dice % 5 < 2 && g_list[k].uses < 2) use(k); else if (g_list[k].uses) rest(k);
        if (dice % 97 == 0) session_ends();
        else if (dice % 89 == 0) for (int i = 0; i < WRITTEN; i++) while (g_list[i].uses) rest(i);
        if (dice % 97 < 2 || dice % 89 == 0) { g_clock_stands = dice % 97 < 2; int pause = (int)(dice % 23); while (pause--) game_second(); g_clock_stands = 0; }
        if (dice % 41 == 0) { P = who; row((int)(dice / 41 % (uint32_t)F->sets)); }
        if (dice % 997 == 0) face_new_game();
        in += walk_of(who, g_face[who].in) && walks_as(who, g_face[who].in); game_second();
    }
    assert(in > 2000 && !notes);
    for (int i = 0; i < WRITTEN; i++) while (g_list[i].uses) rest(i);
    for (P = 0; P < FACE_PLAYERS; P++) row(0);
    seconds(30); assert(walks_as(0, 0) && walks_as(1, 0));
    printf("40000 seconds of play: the walk of the look was in for %d looks, never changed under a filled list\n", in);
    puts("walk of the looks: tests passed");
    return 0;
}
#endif
