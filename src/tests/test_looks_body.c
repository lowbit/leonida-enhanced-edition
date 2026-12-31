/* needs: HAS_WORLD */
/* The body of a look (looks_body.h), in the made-up game of test_faces.c with what a body needs beside it: the training pieces, the list of presets, the relief of Jason's
   body and the sets of clothes that say a height. Read back as the game reads it: which slider and which bone has which value at every level of the training.
   With a file in PRESETS (the game's own anim_animblackboard_presets) the names of the bones are compared with every preset of the game too.
   Everything here goes by body_numbers.h: with a build or a height switched off there (1 to 0) the tests stay right. */
#define WITH_BODY
#ifndef MEM_PARTS
#define MEM_PARTS 7
#endif
#define main faces_main
#include "test_faces.c"
#undef main

/* For each slider a ready preset of the game with a value above 0 and one below (0 = the game has none): the preset, the value there and the bone that has that value.
   Taken from the values. "More" and "less" were once swapped for eight sliders, because their order in the file had been believed. */
static const struct { uint32_t slider; struct { uint32_t preset; int by; uint32_t bone; } more, less; } WITNESS[] = {
    { 0x8D9F6ACFu, { 0x0D0F56ABu, 20, 0x722B3991u }, { 0x057EBFADu, -70, 0xE79422CFu } },
    { 0x3CE443F0u, { 0x02F16D3Cu, 60, 0xEFC858C0u }, { 0x0480E996u, -40, 0x74A5940Eu } },
    { 0x7D605FDCu, { 0x08A8E70Cu, 40, 0xB65F7951u }, { 0x0640600Au, -20, 0x1D70BFC2u } },
    { 0x04C1466Fu, { 0x0C80624Cu, 80, 0x4C92B04Au }, { 0x07971CC1u, -90, 0xB3925C52u } },
    { 0x4C36E931u, { 0x0D65B005u, 30, 0xFBC18785u }, { 0x07466E65u, -20, 0x47164EB7u } },
    { 0xD58EF471u, { 0x1B99C5B7u, 40, 0x7E5F130Bu }, { 0x14093E89u, -100, 0x49C5AC98u } },
    { 0x15D0A4A8u, { 0x0FEB2BCBu, 80, 0x0978BF99u }, { 0x0CE381F4u, -60, 0x596B89F1u } },
    { 0xDE96EAB6u, { 0x03D16692u, 90, 0xB0C81E7Fu }, { 0x0319E8C2u, -100, 0x9FFEC641u } },
    { 0x9CEDFC34u, { 0x0E3EE812u, 90, 0x334633C1u }, { 0x343CB9E7u, -40, 0xEFC4DBFFu } },
    { 0x4FA37EEAu, { 0x09D2FCEEu, 20, 0x6D8264CAu }, { 0x0E00E4A8u, -40, 0xFB039566u } },
    { 0x8AB16CDEu, { 0x1566602Eu, 100, 0x525A6395u }, { 0x026136CDu, -100, 0x7636CA63u } },
    { 0x488AAFC9u, { 0x024D9162u, 40, 0xC8A41369u }, { 0x0C1E332Cu, -20, 0x5A7029E5u } },
    { 0x9CE13CA4u, { 0x09BC522Du, 80, 0x083E8443u }, { 0, 0, 0 } },
    { 0x9E38A73Eu, { 0x16BF18B2u, 80, 0x860A629Au }, { 0x280E3BDEu, -38, 0x561A14CCu } },
    { 0x1342F586u, { 0x9C317D7Cu, 20, 0x2267FEEBu }, { 0x7B81DF5Au, -9, 0xC9A021C1u } },
    { 0x38E83680u, { 0x1A7A1E8Fu, 80, 0x798AA11Fu }, { 0, 0, 0 } },
    { 0xACC9E540u, { 0x0CA4FA45u, 60, 0xF8CA1901u }, { 0, 0, 0 } },
    { 0x10E5DBA7u, { 0x0037742Du, 100, 0x33C4E1EAu }, { 0x37F1F21Du, -74, 0xA4B78DE6u } },
    { 0x2BAE83F2u, { 0x0A63C0A9u, 80, 0xFC1AAED3u }, { 0x280E3BDEu, -13, 0xD480A9EEu } },
    { 0x020FBAE0u, { 0x783BA46Fu, 20, 0x3F088CD7u }, { 0xEA0EF98Au, -44, 0x0CCCE700u } },
    { 0xAF123D68u, { 0x61D9F07Cu, 80, 0x97D111CFu }, { 0xEA0EF98Au, -56, 0x260C5EFDu } },
    { 0xF4992B1Fu, { 0x0CBE18E3u, 80, 0xAB82DA7Bu }, { 0, 0, 0 } },
    { 0x5E046BF7u, { 0x1D8C174Bu, 40, 0x9E37DC2Eu }, { 0xD3034FD1u, -5, 0xEE5EFE7Cu } },
    { 0x7F76781Du, { 0x5E4B68E6u, 80, 0x37657A6Bu }, { 0, 0, 0 } },
    { 0x70B0D600u, { 0x004D9AC2u, 40, 0x377B0101u }, { 0x23B0FD23u, -100, 0x48F90678u } },
    { 0xBD1A803Cu, { 0x0253424Cu, 60, 0xA064C82Bu }, { 0x09135822u, -40, 0x9B89A2B0u } },
    { 0x2651EB30u, { 0x13FFA783u, 40, 0xB3E7142Fu }, { 0x22D04C18u, -60, 0x36C800C8u } },
    { 0x6D8AC802u, { 0x008CDBD3u, 40, 0xA64A2B22u }, { 0x068FD5F6u, -30, 0xEE16A69Cu } },
    { 0xC88F0058u, { 0x78EB830Du, 100, 0xC0FD5915u }, { 0, 0, 0 } },
    { 0xB51B08C2u, { 0x084BA9E2u, 100, 0xF9BC636Eu }, { 0x053C1427u, -60, 0x12B6DD5Fu } },
    { 0x70810061u, { 0x0B06A482u, 20, 0x6C83D62Bu }, { 0, 0, 0 } },
    { 0x6771D74Bu, { 0x0A1F0C77u, 40, 0x5A502AE2u }, { 0x71D55556u, -68, 0xCCD04271u } },
    { 0x0C638D39u, { 0x4F01F94Bu, 40, 0xA981E727u }, { 0, 0, 0 } },
    { 0xB0EAE798u, { 0x203BACC4u, 90, 0x8A7D0C78u }, { 0x06D56506u, -40, 0xB2EFCB7Fu } },
};
#define WITNESSES (int)(sizeof WITNESS / sizeof *WITNESS)

/* ---- what the made-up game has besides */
#define TRAINING 0x400                    /* the training pieces: so far behind the others in the list's records */
static const uint64_t PRESETS = 0x25000000, CLOTHES = 0x2500C000;
static int g_scatter;                     /* the sliders of a preset do not lie one behind the other */
static uint64_t training_at(int who, int i) { return record_at(TRAINING + who * 16 + i); }
static uint64_t training_entries(int who, int i) { return RECORDS + 0x58 * TRAINING + 0x1000 + 0x100 * (uint64_t)(who * 16 + i); }
static uint64_t preset_at(int who) { return PRESETS + 0x8000 + 0x2000 * (uint64_t)who; }
static uint64_t slider_at(int who, int i) { return preset_at(who) + 0x18 * (uint64_t)i + (g_scatter ? 0x200 * (uint64_t)(i / 5) : 0); }
static uint64_t bone_at(int who, int i) { return preset_at(who) + 0x1C00 - 0x20 * BODY_SLOTS + 0x20 * (uint64_t)i; }
static uint64_t clothes_at(int who, int i) { return CLOTHES + 0x2000 + 0x50 * (uint64_t)(who * BODY_SETS + i); }
static uint64_t relief_at(int i) { return get(record_of(BODY_RELIEF[i].piece) + 0x10, 8) + 0x18; }
static uint64_t item_at(uint32_t number) {      /* a free place in the groups of presets, or the one it has */
    for (uint32_t g = number >> 7 & 3;; g = (g + 1) & 3) for (uint32_t i = 0; i < 16; i++) {
        uint64_t at = PRESETS + 0x100 + 0x310 * g;
        if (get(at + i, 1) == 0x80 || get(at + 0x10 + 0x30 * i, 4) == number) { put(at + i, number & 0x7F, 1); put(at + 0x10 + 0x30 * i, number, 4); return at + 0x10 + 0x30 * i; }
    }
}
static void body_memory(void) {
    g_mem[4].at = (g_base + BODY_PRESETS) & ~0xFFFull; g_mem[5].at = RECORDS + 0x58 * TRAINING; g_mem[6].at = PRESETS;
}
static void body_own(void) {              /* the numbers as the game's files have them */
    for (int w = 0; w < FACE_PLAYERS; w++) {
        const struct body_lead *l = &BODY_LEAD[w];
        for (int i = 0; i < l->slots; i++) {
            put(slider_at(w, i) + 0xC, BODY_SLIDER[l->slot[i].slider].name, 4); put(slider_at(w, i) + 0x10, body_float(l->slot[i].by, 100), 4);
            int by = 0; for (int k = 0; k < l->slots; k++) if (l->slot[k].slider == l->bone[i].slider) by = l->slot[k].by;
            put(bone_at(w, i), BODY_SLIDER[l->bone[i].slider].bone[l->bone[i].less], 4); put(bone_at(w, i) + 0x10, body_float(abs(by), 100), 4);
        }
        for (int i = 0; i < l->states; i++) { put(training_entries(w, i) + 0x80, l->state[i][1], 4); put(training_entries(w, i) + 0x84, l->state[i][2], 4); }
    }
    for (int i = 0; i < BODY_RELIEFS; i++) for (int k = 0; k < 2; k++) put(relief_at(i) + 8 * (uint64_t)k, BODY_RELIEF[i].own[k], 8);
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < BODY_LEAD[w].sets; i++) put(clothes_at(w, i) + 0x4C, body_float(BODY_LEAD[w].height, 1000), 4);
}
static void body_files(void) {
    for (int w = 0; w < FACE_PLAYERS; w++) for (int i = 0; i < BODY_LEAD[w].states; i++) {
        uint64_t r = training_at(w, i), e = training_entries(w, i);
        list_add(BODY_LEAD[w].state[i][0], (uint32_t)(TRAINING + w * 16 + i));
        put(r, BODY_LEAD[w].state[i][0], 4); put(r + 0xC, 1, 4); put(r + 0x30, e, 8); put(r + 0x38, 4, 2);
        static const uint32_t KEYS[4] = { 0x0E56E910, BODY_PRESET_KEY, 0x3A57A0FC, BODY_MUSCLES_KEY };
        for (uint32_t k = 0; k < 4; k++) { put(e + 0x18 * k, KEYS[k], 4); put(e + 0x18 * k + 8, k == 2 ? 2 : 1, 4); put(e + 0x18 * k + 0x10, e + (k == 1 ? 0x80 : k == 3 ? 0x84 : 0x90), 8); }
    }
    for (int i = 0; i < BODY_RELIEFS; i++) put(record_of(BODY_RELIEF[i].piece) + 0xC, 1, 4);
    put(g_base + BODY_PRESETS, PRESETS + 0x40, 8); put(PRESETS + 0x40, 4, 4); put(PRESETS + 0x48, PRESETS + 0x100, 8);
    for (int g = 0; g < 4; g++) memset(mem(PRESETS + 0x100 + 0x310 * (uint64_t)g, 16), 0x80, 16);
    for (uint32_t i = 0; i < 20; i++) item_at((JASON_PRESET & 0x1FF) | (i + 1) << 9);       /* his group is full, he is in the next one */
    for (int w = 0; w < FACE_PLAYERS; w++) {
        const struct body_lead *l = &BODY_LEAD[w]; uint64_t p = item_at(l->preset);
        put(p + 8, l->preset, 4); put(p + 0x14, l->slots, 4); put(p + 0x18, preset_at(w) + 0x1C00, 8); put(p + 0x24, l->slots, 4); put(p + 0x28, bone_at(w, 0), 8);
        for (int i = 0; i < l->slots; i++) { put(preset_at(w) + 0x1C00 + 8 * (uint64_t)i, slider_at(w, i), 8); put(slider_at(w, i) + 8, BODY_SPACE, 4); put(bone_at(w, i) + 4, BODY_PLAIN_NUMBER, 4); }
    }
    /* the sets of clothes: three lists like those of the pieces, Jason's are in the first one and Lucia's in the third */
    put(g_base + BODY_CLOTHES, CLOTHES, 8);
    for (int w = 0; w < FACE_PLAYERS; w++) {
        const uint64_t list = CLOTHES + 0x60 * (uint64_t)w, table = CLOTHES + 0x400 + 0x800 * (uint64_t)w;
        put(list + 0x10, clothes_at(0, 0), 8); put(list + 0x18, 4, 4); put(list + 0x20, table, 8); put(list + 0x28, 1, 1);
        for (uint64_t g = 0; g < 4; g++) memset(mem(table + g * 0xD0, 16), 0x80, 16);
        for (int i = 0; i < BODY_LEAD[w].sets; i++) for (uint32_t n = BODY_LEAD[w].set[i], g = n >> 7 & 3, k = 0;; k++) {
            if (k == 16) { g = (g + 1) & 3; k = 0; }
            const uint64_t at = table + 0xD0 * g;
            if (get(at + k, 1) != 0x80) continue;
            put(at + k, n & 0x7F, 1); put(at + 0x10 + 12 * k, n, 4); put(at + 0x14 + 12 * k, (uint64_t)(w * BODY_SETS + i), 4); put(clothes_at(w, i), n, 4);
            break;
        }
    }
    body_own();
}

/* ---- what the game makes of it */
static int slider_no(uint32_t name) { int k = 0; while (k < BODY_BY && BODY_SLIDER[k].name != name) k++; assert(k < BODY_BY); return k; }
static float number(uint64_t at) { uint32_t v = (uint32_t)get(at, 4); float f; memcpy(&f, &v, 4); return f; }
static int near(float f, int by) { return f * 100 > (float)by - 0.1f && f * 100 < (float)by + 0.1f; }
static const struct body *line_of(int who, int set) { for (size_t i = 0; set && i < sizeof BODIES / sizeof *BODIES; i++) if (!strcmp(BODIES[i].name, FACES[who].set[set].name)) return BODIES[i].build || BODIES[i].tall ? &BODIES[i] : NULL; return NULL; }
/* 1 = at every level of the training this player has the body of that set, in all of its parts */
static int wears(int who, int set) {
    const struct body *b = line_of(who, set); const struct body_lead *l = &BODY_LEAD[who]; const int height = b && b->tall ? b->height : l->height;
    if (b && !b->build) b = NULL;
    int by[BODY_BY] = { 0 }, had[BODY_BY] = { 0 }, boned[BODY_BY] = { 0 };
    if (b) for (int k = 0; k < BODY_BY; k++) by[k] = b->by[k]; else for (int i = 0; i < l->slots; i++) by[l->slot[i].slider] = l->slot[i].by;
    for (int i = 0; i < l->slots; i++) {
        int k = slider_no((uint32_t)get(slider_at(who, i) + 0xC, 4));
        if (had[k]++ || !near(number(slider_at(who, i) + 0x10), by[k])) return 0;
        uint32_t bone = (uint32_t)get(bone_at(who, i), 4); int side = 0;
        for (k = 0; k < BODY_BY && BODY_SLIDER[k].bone[0] != bone; k++) if (BODY_SLIDER[k].bone[1] == bone) { side = 1; break; }
        if (k == BODY_BY || boned[k]++ || !near(number(bone_at(who, i) + 0x10), abs(by[k])) || (by[k] && side != (by[k] < 0))) return 0;
    }
    for (int k = 0; k < BODY_BY; k++) if (had[k] != boned[k] || (by[k] && !had[k])) return 0;
    for (int i = 0; i < l->states; i++) {
        uint64_t e = training_entries(who, i);
        if (get(e + 0x80, 4) != (b ? l->preset : l->state[i][1]) || get(e + 0x84, 4) != (b ? 0 : l->state[i][2])) return 0;
    }
    for (int i = 0; who == FACE_OF_JASON && i < BODY_RELIEFS; i++) for (int k = 0; k < 2; k++)
        if (get(relief_at(i) + 8 * (uint64_t)k, 8) != (!b ? BODY_RELIEF[i].own[k] : i < 2 ? b->relief[2 * i + k] : BODY_RELIEF[i].plain[k])) return 0;
    for (int i = 0; i < l->sets; i++) if (!near(number(clothes_at(who, i) + 0x4C) * 10, height)) return 0;
    return 1;
}
static int numbers(int who, int from, int to) {      /* how many of them have to be written; Roxy's height is Lucia's */
    uint32_t a[BODY_NUMBERS], b[BODY_NUMBERS]; int n = body_image(who, line_of(who, from), a), d = 0; body_image(who, line_of(who, to), b);
    for (int i = 0; i < n; i++) d += a[i] != b[i];
    return d;
}
/* the order of the writes: no training piece names the preset before all of it is that person's, on the way in and out. A Leonida that could neither go on nor put back leaves it so */
static int in_order(int who, int set) {
    const struct body_lead *l = &BODY_LEAD[who]; uint32_t v[BODY_NUMBERS]; int whole = 1; body_image(who, line_of(who, set), v);
    for (int i = 0; i < l->slots; i++) for (int k = 0; k < 2; k++) whole &= get(slider_at(who, i) + 0xC + 4 * (uint64_t)k, 4) == v[2 * i + k] && get(bone_at(who, i) + 0x10 * (uint64_t)k, 4) == v[2 * (l->slots + i) + k];
    for (int i = 0; i < l->states; i++) if (l->state[i][1] != l->preset && get(training_entries(who, i) + 0x80, 4) == l->preset && !whole) return 0;
    return 1;
}
static void between_bones(void) { put(bone_at(P, 2), 0x77777777, 4); }
static uint64_t place(int who, int i) { static struct body_seen s; assert(!body_look(who, &s) && i < s.n); return s.at[i]; }

/* the game's own file: a head {kind, size} for each part, then the parts (after each head 8 bytes AA); a pointer there is {number of the part in the low 20 bits, place in it above them} */
static uint8_t *g_file; static uint64_t g_part[64], g_parts;
static uint32_t file_u32(uint64_t at) { uint32_t v; memcpy(&v, g_file + at, 4); return v; }
static uint64_t file_ptr(uint64_t at) { uint64_t v; memcpy(&v, g_file + at, 8); return (v & 0xFFFFF) && (v & 0xFFFFF) <= g_parts ? g_part[(v & 0xFFFFF) - 1] + (v >> 20) : 0; }
static void presets_of_the_game(const char *path) {
    FILE *f = fopen(path, "rb"); assert(f); fseek(f, 0, SEEK_END); size_t size = (size_t)ftell(f); rewind(f); g_file = malloc(size); assert(g_file && fread(g_file, 1, size, f) == size && !memcmp(g_file, "PSIN", 4)); fclose(f);
    uint64_t o = 8, len[64], seen = 0, right = 0; int with[BODY_BY] = { 0 };
    for (; file_u32(o + 8) == 0xAAAAAAAA; o += 16) { assert(g_parts < 64); len[g_parts++] = file_u32(o + 4); }
    o = (o + 15) & ~15ull; for (uint64_t k = 0; k < g_parts; k++) { g_part[k] = o; o = (o + len[k] + 15) & ~15ull; }
    for (uint64_t g = g_part[1]; g < g_part[1] + len[1]; g += 0x310) for (uint64_t i = 0; i < 16; i++) {
        const uint64_t p = g + 0x10 + 0x30 * i, list = file_ptr(p + 0x18), bones = file_ptr(p + 0x28); const uint32_t n = file_u32(p + 0x14), m = file_u32(p + 0x24);
        if (g_file[g + i] & 0x80 || !list || !bones) continue;
        seen++;
        for (uint32_t k = 0; k < n; k++) {
            const uint64_t s = file_ptr(list + 8 * k); float v, w; int no = 0; memcpy(&v, g_file + s + 0x10, 4);
            while (no < BODY_BY && BODY_SLIDER[no].name != file_u32(s + 0xC)) no++;
            if (file_u32(s + 8) != BODY_SPACE || no == BODY_BY || !v) continue;
            for (uint32_t j = 0; j < m; j++) for (int less = 0; less < 2; less++) if (file_u32(bones + 0x20 * j) == BODY_SLIDER[no].bone[less]) {
                memcpy(&w, g_file + bones + 0x20 * j + 0x10, 4);
                if (less == (v < 0) && w == (v < 0 ? -v : v)) { right++; with[no]++; } else if (w && less != (v < 0)) { printf("preset %08X: slider %08X\n", file_u32(p), BODY_SLIDER[no].name); assert(!"a bone for more and one for less are swapped"); }
            }
        }
    }
    for (int k = 0; k < BODY_BY; k++) assert(with[k] > 9);
    printf("%llu presets of the game, %llu values of the 34 sliders stand behind the bone they should\n", (unsigned long long)seen, (unsigned long long)right); free(g_file);
}

#ifndef WITH_WALK                         /* test_looks_walk.c takes all above */
int main(void) {
    /* the names of the bones: each slider's two against the game's own presets */
    assert(WITNESSES == BODY_BY);
    for (int k = 0; k < WITNESSES; k++) {
        assert(BODY_SLIDER[k].name == WITNESS[k].slider && WITNESS[k].more.by > 0 && BODY_SLIDER[k].bone[0] == WITNESS[k].more.bone && BODY_SLIDER[k].bone[1] && BODY_SLIDER[k].bone[1] != WITNESS[k].more.bone);
        assert(!WITNESS[k].less.preset || (WITNESS[k].less.by < 0 && BODY_SLIDER[k].bone[1] == WITNESS[k].less.bone));
        for (int i = 0; i < k; i++) for (int j = 0; j < 4; j++) assert(BODY_SLIDER[k].name != BODY_SLIDER[i].name && BODY_SLIDER[k].bone[j & 1] != BODY_SLIDER[i].bone[j >> 1]);
    }
    /* and every value below 0 that we write has such a preset behind it */
    for (size_t i = 0; i < sizeof BODIES / sizeof *BODIES; i++) for (int k = 0; k < BODY_BY; k++) assert(BODIES[i].by[k] >= 0 || WITNESS[k].less.preset);
    if (getenv("PRESETS")) presets_of_the_game(getenv("PRESETS"));

    /* a line for every face and none too many, and the numbers themselves: compared with the game's files once, so a slip of the finger shows here */
    static const struct { const char *name; uint64_t sum; } SUMS[] = {
        { "Jason", 0x488fb1ff8c3fb68cull },
        { "Cal", 0xb7e011d0749ccab6ull },
        { "Brian", 0xaa1e5f969c07fa1cull },
        { "Kent Paul", 0x8b7fde59da39946full },
        { "Raul", 0x3788a1dee44401e7ull },
        { "Donnie", 0x80e5fe70b054d110ull },
        { "Dre'Quan", 0x2e070279b7d5ba68ull },
        { "Boobie", 0xabb0370869e322adull },
        { "Skunk Ape", 0x2c9ec5ea546db380ull },
        { "Gallo", 0x6f3279f37566d44eull },
        { "Todd", 0x529909a27cef7217ull },
        { "Kirk", 0x80e5a346ff7ebb69ull },
        { "Lucia", 0x7d64a24acfe61c6eull },
        { "Mandy", 0x4086cfc71f335828ull },
        { "Vicki", 0x4c04d5add5ad2f46ull },
        { "Andrea", 0xe88e6de4d61df328ull },
        { "Roxy", 0x90c14478ffa6dde1ull },
        { "Bae-Luxe", 0xb7048f356e21c18eull },
    };
    int right = 1; size_t lines = 0;
    for (P = 0; P < FACE_PLAYERS; P++) for (int w = 0; w < F->sets; w++) {
        const struct body_lead *l = &BODY_LEAD[P]; const struct body *b = NULL;
        for (size_t i = 0; w && i < sizeof BODIES / sizeof *BODIES; i++) if (!strcmp(BODIES[i].name, F->set[w].name)) { assert(!b); b = &BODIES[i]; lines++; }
        assert(!w == !b);
        uint32_t v[BODY_NUMBERS]; struct body all; if (b) { all = *b; all.build = all.tall = 1; } const int n = body_image(P, b ? &all : NULL, v); uint64_t sum = 0xcbf29ce484222325ull; size_t k = 0; int parts = 0;
        assert(n == 4 * l->slots + l->sets + (P == FACE_OF_JASON ? 4 * BODY_RELIEFS : 0) + 2 * l->states && l->slots <= BODY_SLOTS);
        for (int i = 0; b && i < BODY_BY; i++) parts += b->by[i] != 0;
        assert(parts <= l->slots && (!b || (b->height > 900 && b->height < 1200 && !b->relief[0] == (P == FACE_OF_LUCIA))));
        for (int i = 0; i < n; i++) for (int c = 0; c < 32; c += 8) sum = (sum ^ (v[i] >> c & 0xFF)) * 0x100000001b3ull;
        while (k < sizeof SUMS / sizeof *SUMS && strcmp(SUMS[k].name, F->set[w].name)) k++;
        if (k == sizeof SUMS / sizeof *SUMS || SUMS[k].sum != sum) { printf("{ \"%s\", 0x%016llxull },\n", F->set[w].name, (unsigned long long)sum); fflush(stdout); right = 0; }
    }
    assert(right && lines == sizeof BODIES / sizeof *BODIES);

    for (P = 0; P < FACE_PLAYERS; P++) for (g_scatter = 0; g_scatter < 2; g_scatter++) {
    const struct body_lead *l = &BODY_LEAD[P];
    /* off: looked at once, nothing written, then nothing is read either */
    playing(0); assert(wears(P, 0) && wears(!P, 0)); g_reads = 0; second(100); assert(!g_reads && !changed());

    for (int w = 1; w < F->sets; w++) {
        /* on before the start: in before anybody is built, also when the game reads its files over it, and the presets come later than the pieces */
        new_game(); ON(w) = 1; read_files(0); put(g_base + BODY_PRESETS, 0, 8); face_early(); build(); assert(g_seen == w && wears(P, 0) && verdict == CHECK_WAITS && strstr(text, "not the body"));
        put(g_base + BODY_PRESETS, PRESETS + 0x40, 8); face_early(); assert(wears(P, w) && verdict == CHECK_OK && !strstr(text, "the body too") == !line_of(P, w));
        own_numbers(); body_own(); face_early(); assert(wears(P, w)); body_own(); for (int k = 0; k < BODY_REST; k++) face_early(); assert(wears(P, w)); g_play_s = 1; second(2);
        /* and in play: with the face at once, alone after a few looks. A quiet game has nothing written and nothing said */
        own_numbers(); body_own(); second(1); assert(wears(P, w)); body_own(); second(BODY_REST + 1); assert(wears(P, w));
        g_writes = said = 0; second(300); assert(!g_writes && !said && !notes && wears(!P, 0));

        /* switched live from everybody to everybody, and off is byte for byte the game's */
        for (int o = 0; o < F->sets; o++) {
            playing(0); assert(!row(w) && wears(P, w) && wears(!P, 0)); g_writes = 0; assert(!row(o) && wears(P, o) && wears(!P, 0));
            assert(!row(0) && !changed() && wears(P, 0));
        }
        /* Leonida is started again: with the row off the body goes, with another one that one's comes */
        playing(0); row(w); face_new_game(); ON(w) = 0; second(3); assert(!changed());
        row(w); face_new_game(); ON(w) = 0; ON(w % (F->sets - 1) + 1) = 1; second(3); assert(wears(P, w % (F->sets - 1) + 1));

        /* a write that fails, each of them, on the way in, to another one and out: refused, half of the 4 bytes arrive, or refused from then on, also when it puts back */
        const int o = w % (F->sets - 1) + 1, way[3][2] = { { 0, w }, { w, o }, { w, 0 } };
        for (int k = 0; k < 3; k++) for (int how = 0; how < 3; how++) for (int n = 1, all = numbers(P, way[k][0], way[k][1]); n <= all; n++) {
            const int from = way[k][0], to = way[k][1];
            playing(0); if (from) row(from); static uint8_t start[sizeof g_mem]; memcpy(start, g_mem, sizeof g_mem);
            g_writes = 0; g_fail_at = n; g_fail_how = how; int r = body_put(P, to);
            if (r == 1) { assert(how == 1 && wears(P, to)); continue; }      /* the half that arrived was all there was to it */
            assert(r == FACE_REFUSED && !g_stopped && (how == 2 ? n == 1 || strstr(logged, "NOT put back") : !memcmp(start, g_mem, sizeof g_mem)));
            assert(how < 2 || k == 1 || in_order(P, to ? to : from));
            g_fail_at = 0; assert(body_put(P, to) == 1 && wears(P, to) && !body_put(P, to)); assert(body_put(P, 0) >= 0 && wears(P, 0));
        }
        /* the same through the row: the face goes in and stays, the body follows as soon as it can; off too */
        if (numbers(P, 0, w)) for (int n = 1; n <= 3; n++) {
            playing(0); g_fail_at = F->places + n; g_fail_how = 2; assert(!row(w)); build(); assert(g_seen == w && !wears(P, w)); second(3); assert(verdict == CHECK_WAITS && !notes);
            second(12); assert(verdict == CHECK_WRONG && strstr(text, "not the body") && strstr(logged, "body of") && !notes); said = 0; second(20); assert(!said);
            g_fail_at = 0; second(2); assert(wears(P, w) && verdict == CHECK_OK);
            g_writes = 0; g_fail_at = F->places + n; assert(!row(0) && strstr(logged, "off, but the body was not changed")); second(30); assert(!wears(P, 0)); g_fail_at = 0; second(2); assert(!changed()); g_reads = 0; second(50); assert(!g_reads);
        }
        /* the game cannot be stopped, or it closes */
        playing(0); g_no_stop = 1; assert((body_put(P, w) == FACE_REFUSED || !numbers(P, 0, w)) && !changed()); g_no_stop = 0;
        g_closed = 1; g_reads = 0; assert(body_put(P, w) == FACE_REFUSED && !g_reads); g_closed = g_own_gone = 0;
        /* it closes while it stands still: nothing is written any more, also not back; in the middle of the writes, and with a write that is refused by that */
        const int most = numbers(P, 0, w);
        if (most) { playing(0); g_between = between_closes; assert(body_put(P, w) == FACE_REFUSED && !changed() && !g_writes && !g_stopped); }
        for (int n = 1; n <= most; n++) for (int how = 0; how < 2; how++) {
            playing(0); g_close_at = n; if (how) { g_fail_at = n; g_fail_how = 2; }
            int r = body_put(P, w); assert(!g_stopped && (r == 1 ? g_writes == most && most - n < 16 : r == FACE_REFUSED && g_own_gone && (how ? g_writes == n : g_writes - n < 16)));
        }
        for (int n = 1; n <= most; n++) {            /* a write is refused, and it closes while the others are put back */
            playing(0); g_fail_at = n; g_fail_how = 0; g_close_at = n + 1;
            assert(body_put(P, w) == FACE_REFUSED && !g_stopped && g_writes <= n + 16);
        }
    }
    /* a number nobody knows, in each place: the body is left as it is, all of it; the face goes in. Said once, in the log and in CHECK, and never on the screen. Off is taken */
    int w = 1; while (!numbers(P, 0, w)) w++;
    playing(0); struct body_seen s; assert(!body_look(P, &s)); const int all = s.n;
    for (int i = 0; i < all; i++) {
        playing(0); const uint64_t at = place(P, i); const uint32_t was = (uint32_t)get(at, 4); put(at, 0x01234567, 4); keep();
        assert(body_put(P, w) == -1 && !changed() && !g_writes && strstr(g_body_why, "01234567")); assert(!row(w)); build(); assert(g_seen == w); said = 0; second(30);
        assert(get(at, 4) == 0x01234567 && said == 1 && strstr(logged, "01234567") && verdict == CHECK_WRONG && strstr(text, "not the body") && !notes);
        assert(!row(0) && !changed() && strstr(logged, "off, but the body was not changed")); second(10); g_reads = said = 0; second(50); assert(!g_reads && !said && !changed());
        put(at, was, 4); assert(!row(w) && wears(P, w)); put(at, 0x01234567, 4); keep(); g_writes = 0; assert(body_put(P, 0) == -1 && !changed() && !g_writes);
    }
    /* a mix of two bodies, as a Leonida leaves that was ended between two writes: mended, on and off */
    for (int i = 1; i < all; i++) for (int off = 0; off < 2; off++) {
        uint32_t v[BODY_NUMBERS]; playing(0); assert(body_image(P, line_of(P, w), v) == all); uint64_t at[BODY_NUMBERS]; for (int k = 0; k < all; k++) at[k] = place(P, k);
        for (int k = 0; k < i; k++) put(at[off ? all - 1 - k : k], v[off ? all - 1 - k : k], 4);
        ON(w) = !off; face_new_game(); second(3); assert(off ? !changed() : wears(P, w));
    }
    /* it changes between our look and the stop */
    playing(0); g_between = between_bones; assert(body_put(P, w) == -1 && !g_writes && !g_stopped && get(bone_at(P, 2), 4) == 0x77777777);

    /* lists that are not as they should be: nothing written, the search ends, and why is said */
    for (int bad = 0; bad < 24; bad++) {
        playing(0); const uint64_t p = item_at(l->preset), e = training_entries(P, 2), r = training_at(P, 2);
        switch (bad) {
        case 0: put(g_base + BODY_PRESETS, 0, 8); break;
        case 1: put(g_base + BODY_PRESETS, 0x900000000ull, 8); break;
        case 2: put(PRESETS + 0x40, 3, 4); break;
        case 3: put(PRESETS + 0x40, 0x80000000u, 4); break;
        case 4: put(PRESETS + 0x48, ~0ull, 8); break;
        case 5: put(p, 5, 4); break;
        case 6: put(p + 8, 5, 4); break;
        case 7: put(p + 0x14, l->slots + 1u, 4); break;
        case 8: put(p + 0x24, l->slots - 1u, 4); break;
        case 9: put(p + 0x18, 0, 8); break;
        case 10: put(p + 0x28, 0x900000000ull, 8); break;
        case 11: put(slider_at(P, 3) + 8, 5, 4); break;
        case 12: put(bone_at(P, 3) + 4, 5, 4); break;
        case 13: put(preset_at(P) + 0x1C00 + 8 * 7, 0x900000000ull, 8); break;
        case 14: put(e + 0x18, 5, 4); break;                /* the training piece says no preset */
        case 15: put(e + 0x48 + 8, 2, 4); break;            /* two names of muscle pictures */
        case 16: put(e + 0x18 + 0x10, 0x900000000ull, 8); break;
        case 17: put(r + 0x38, 0, 2); break;
        case 18: put(r + 0x38, 0xFFFF, 2); break;
        case 19: put(r + 0x30, 0, 8); break;
        case 20: put(r, 5, 4); break;
        case 21: for (int g = 0; g < 4; g++) memset(mem(PRESETS + 0x100 + 0x310 * (uint64_t)g, 16), 1, 16); break;      /* no free place: the search has to end */
        case 22: put(LISTS + 0x28, 0, 1); break;
        case 23: put(preset_at(P) + 0x1C00 + 8 * 7, slider_at(P, 7) + 1, 8); break;
        }
        keep(); g_reads = 0; g_writes = 0; g_body_why[0] = 0; assert(body_put(P, w) == -1 && !changed() && !g_writes && !g_stopped && g_reads < 200 && g_body_why[0]);
    }
    playing(0); put(clothes_at(P, 1), 5, 4); keep(); assert(body_put(P, w) == -1 && !changed() && strstr(g_body_why, "clothes"));
    playing(0); put(g_base + BODY_CLOTHES, 0, 8); keep(); assert(body_put(P, w) == -1 && !changed());
    /* Jason's relief is not there */
    if (P == FACE_OF_JASON) { playing(0); put(record_of(BODY_RELIEF[1].piece) + 0xC, 2, 4); keep(); assert(body_put(P, w) == -1 && !changed() && strstr(g_body_why, "relief")); }
    /* hair and beard alone leave the body as it is */
    playing(0); assert(!hair_row(LH_HAIR, 3) && !changed() && wears(P, 0));
    second(8); g_reads = 0; second(40); assert(g_reads < 100);      /* and it is not looked at any more */
    if (!g_scatter) {
        playing(0); g_reads = 0; assert(!body_put(P, 0)); int look = g_reads; g_reads = 0; g_writes = 0; assert(!row(w)); int face = F->places, most = g_writes - face;
        for (int a = 0; a < F->sets; a++) for (int b = 0; b < F->sets; b++) if (numbers(P, a, b) > most) most = numbers(P, a, b);
        second(4 * BODY_REST); g_reads = 0; second(4 * BODY_REST); printf("%s: %d numbers, a look %d reads (one in %d looks at the face), at most %d writes\n", F->who, all, look, BODY_REST, most);
    }
    }
    /* both at once */
    g_scatter = 0; P = FACE_OF_JASON; playing(0); assert(!row(1)); P = FACE_OF_LUCIA; assert(!row(2) && wears(0, 1) && wears(1, 2)); P = FACE_OF_JASON; assert(!row(0) && wears(0, 0) && wears(1, 2)); P = FACE_OF_LUCIA; assert(!row(0) && !changed());
    puts("body of the looks: tests passed");
    return 0;
}
#endif
