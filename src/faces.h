/* Jason's Look and Lucia's Look rows: each is drawn with the face of another grown-up character of the story. Included by vipatch.c. The face is
   data only, the hair, beard and their colours need a hook (looks_hair.h). They come with the look, or from the person that Jason's Hair, Jason's
   Beard and Lucia's Hair name, also with the look off.
   The game keeps lists of body pieces. A record says what a piece number draws: model, skin picture, head file. All these people share one body
   model, skeleton and way to walk, so a few numbers in the records of Jason's or Lucia's own pieces give the other head, eyes, brows and lashes.
   They stay themselves for the story and in a save, which holds piece numbers only. The skin of the body comes along: the
   skin tone, and its pictures where the lead's own do not fit the face. The tone is one name for the whole person, in an entry that any
   piece worn may have. Their own lower body has an entry with the skin's class that three more of their pieces have as well: that one is made the
   tone. The class itself stays theirs: it picks variants of clothes, not the color. The build comes along too (looks_body.h), and the walk (looks_walk.h).
   Lucia has two head pieces with the same head, one for a set of clothes of its own. Jason's second one is left out, because another person has it
   too. His brows and lashes are shared with a few people, who change with him.
   Most of these records are not worn themselves: a piece is worn that is based on them. What such a piece leaves empty the game takes from the base,
   but where it has states of its own (Lucia's heads and eyes, Jason's eyes) the game fills them with the base's numbers once, right after it has
   read the file. From then on the base alone changes nothing there, so the worn piece gets the numbers as well.
   The game reads a record when it builds somebody: at a load and at a change of clothes. Nothing is written unless all numbers are known. */
#ifndef LEONIDA_FACES_H
#define LEONIDA_FACES_H
#include "face_numbers.h"

/* Where a number is: a field of one of the record's states (key = offset), the same in a worn piece, where 0 = not filled yet: the base's number goes
   for it, and the game puts it there itself. Or a picture named in that state, the value of one of the record's entries
   (a file, a class, a colour; state = which of its values, and it is the last), FACE_RECORD = a field of the record itself, or FACE_OWN = a field that leads to a place in our own memory, value and key of the entry for the skin tone, or of that for a tattoo.
   n = which one of the FACE_NUMBERS stands there. */
enum { FACE_FIELD, FACE_WORN, FACE_PICTURE, FACE_RECORD, FACE_OWN, FACE_VALUE, FACE_TONE, FACE_TONE_KEY, FACE_TATTOO, FACE_TATTOO_KEY };
struct face_place { const char *what; int piece, kind, state; uint32_t key; int n; };
#define HEAD_PLACES(which, piece) \
    { which "head skin", piece, FACE_FIELD, 0, 0x10, 0 }, { which "head relief", piece, FACE_FIELD, 0, 0x18, 1 }, \
    { which "head wrinkles", piece, FACE_PICTURE, 0, 0x2633887Du, 2 }, \
    { which "head file 1", piece, FACE_VALUE, 0, 0x1C114E61u, 3 }, { which "head file 2", piece, FACE_VALUE, 0, 0x4BFD27DDu, 4 }, \
    { which "head file 3", piece, FACE_VALUE, 0, 0xFCB53480u, 5 }, { which "head file 4", piece, FACE_VALUE, 0, 0xEFE31ADCu, 6 }, \
    { which "head file 5", piece, FACE_VALUE, 0, 0x2138FD87u, 7 }
#define EYE_PLACES(which, state) { "eyes" which, 1, FACE_FIELD, state, 0x08, 8 }, { "eye picture" which, 1, FACE_FIELD, state, 0x10, 9 }
#define SMALL_PLACES { "brows", 2, FACE_FIELD, 0, 0x08, 10 }, { "lashes", 3, FACE_FIELD, 0, 0x08, 11 }
#define WORN_HEAD(which, piece) { which "worn head skin", piece, FACE_WORN, 0, 0x10, 0 }, { which "worn head relief", piece, FACE_WORN, 0, 0x18, 1 }
#define WORN_EYES(which, piece, state) { "worn eyes" which, piece, FACE_WORN, state, 0x08, 8 }, { "worn eye picture" which, piece, FACE_WORN, state, 0x10, 9 }
#define SKIN_PLACE(what, piece, state, n) { what, piece, FACE_FIELD, state, 0x10, n }
/* the colours by name that only Jason's pieces have: laid over the picture of the left and the right eye, of the hair on chest and arms, and of the brows */
#define COLOUR_PLACES(eyes, arms, legs, brows) \
    { "left eye colour", eyes, FACE_VALUE, 0, 0xC5984846u, 18 }, { "right eye colour", eyes, FACE_VALUE, 0, 0x60A7EC66u, 19 }, \
    { "arm hair colour", arms, FACE_VALUE, 1, 0xB28C2B3Fu, 20 }, { "leg hair colour", legs, FACE_VALUE, 1, 0xB28C2B3Fu, 20 }, { "brow colour", brows, FACE_VALUE, 1, 0xB28C2B3Fu, 21 }
/* the hair under his clothes, see JASON_FUR; what is not here is the same for all */
#define FUR_PLACES(piece, worn) \
    { "fur", piece, FACE_FIELD, 0, 0x08, 22 }, { "fur under clothes", piece, FACE_FIELD, 1, 0x08, 23 }, { "fur's picture", piece, FACE_FIELD, 1, 0x10, 24 }, \
    { "fur's relief", piece, FACE_FIELD, 1, 0x18, 25 }, { "fur's material", piece, FACE_FIELD, 1, 0x20, 26 }, \
    { "fur's first picture", piece, FACE_FIELD, 0, 0x10, 27 }, { "fur's first relief", piece, FACE_FIELD, 0, 0x18, 28 }, { "fur's first material", piece, FACE_FIELD, 0, 0x20, 29 }, \
    { "fur's parts", piece, FACE_OWN, 0, 0x60, 36 }, { "fur's parts under clothes", piece, FACE_OWN, 1, 0x60, 36 }, \
    { "how many of the fur's parts", piece, FACE_FIELD, 0, 0x68, 37 }, { "how many of the fur's parts under clothes", piece, FACE_FIELD, 1, 0x68, 37 }, \
    { "fur's class", piece, FACE_FIELD, 0, 0x40, 38 }, { "fur's class under clothes", piece, FACE_FIELD, 1, 0x40, 38 }, { "fur's tint", worn, FACE_RECORD, 0, 0x1C, 39 }
/* Some passers-by wear the same chest hair: they have what he has. The hair on the legs is the same for most men in the game, so only its colour is changed */
#define BODY_PLACES(chest, one, two, mark, other, third, fourth) \
    { "chest hair", chest, FACE_FIELD, 0, 0x08, 30 }, { "first tattoo", one, FACE_VALUE, 0, TATTOO_KEY, 31 }, { "second tattoo", two, FACE_VALUE, 0, TATTOO_KEY, 32 }, \
    { "first mark on the skin", mark, FACE_VALUE, 0, MARK_KEY, 33 }, { "second mark on the skin", other, FACE_VALUE, 0, MARK_KEY, 34 }, { "third mark on the skin", third, FACE_VALUE, 0, MARK_KEY, 35 }, { "fourth mark on the skin", fourth, FACE_VALUE, 0, MARK_KEY, 40 }
#define TATTOO_PLACES(what, piece, n) { what " tattoos", piece, FACE_TATTOO, 0, 0, n }, { "key of the " what " tattoos", piece, FACE_TATTOO_KEY, 0, 0, 20 }
/* What goes along with the face comes last in each list (JASON_ALONG, LUCIA_ALONG: how many), the key of the tone at the very end: face_put goes by it. */
#define TONE_PLACES(piece) { "skin tone", piece, FACE_TONE, 0, 0, 12 }, { "key of the skin tone", piece, FACE_TONE_KEY, 0, 0, 13 }
/* head, eyes, brows, lashes, lower body, second head; worn: head, second head, eyes; upper body, hands,
   for Lucia the details of the lower body and the small upper part, for Jason the undressed one and the ones that name the colours of the arm hair and of the brows, the hair under his clothes, the colour of the hair on his legs, the hair on his chest, his two tattoos and three marks on his skin, the piece he wears of the hair under his clothes, a fourth mark */
static const uint32_t JASON_PIECES[] = { 0x39A585A5u, 0xCB3B9D2Cu, 0xF63C8256u, 0x1C25D5E8u, 0x25789079u, 0x90355D25u, 0xB9BAB173u, 0x6F26D753u, 0x7D49E472u, 0xBB795106u, 0xBDBFEF4Du, 0x0C3EF4A5u,
    0x38C92BD2u, 0xE1E7FB6Du, 0x32FE9E34u, 0xB543C553u, 0x7222BF79u, 0x3E812ED3u, 0xFA76DF1Au, 0x76978833u, 0xDDAD5194u };
static const uint32_t LUCIA_PIECES[] = { 0x202CC73Fu, 0xDDE93772u, 0xAACA11B0u, 0xD76E68C3u, 0x07D27AF3u, 0xB6693D58u, 0x144E6EE3u, 0xA4EE28A8u, 0x9B098D4Eu,
    0x492EEE75u, 0x343C3D48u, 0x5BA5864Bu, 0xC4A50FF5u };
static const struct face_place JASON_PLACES[] = {
    HEAD_PLACES("", 0), EYE_PLACES("", 0), EYE_PLACES(", left only", 1), EYE_PLACES(", right only", 2), SMALL_PLACES,
    WORN_EYES("", 5, 0), WORN_EYES(", left only", 5, 1), WORN_EYES(", right only", 5, 2),
    SKIN_PLACE("upper body", 6, 0, 14), SKIN_PLACE("lower body", 4, 0, 15), SKIN_PLACE("hands", 7, 0, 16),
    SKIN_PLACE("undressed 1", 8, 0, 17), SKIN_PLACE("undressed 2", 8, 1, 17), COLOUR_PLACES(5, 9, 12, 10), FUR_PLACES(11, 19), BODY_PLACES(13, 14, 15, 16, 17, 18, 20), TONE_PLACES(4),
};
static const struct face_place LUCIA_PLACES[] = {
    HEAD_PLACES("", 0), EYE_PLACES("", 0), SMALL_PLACES, HEAD_PLACES("second ", 5),
    WORN_HEAD("", 6), WORN_HEAD("second ", 7), WORN_EYES("", 8, 0),
    SKIN_PLACE("upper body", 9, 0, 14), SKIN_PLACE("lower body", 4, 0, 15), SKIN_PLACE("hands", 10, 0, 16),
    SKIN_PLACE("detail 1", 11, 0, 15), SKIN_PLACE("detail 2", 11, 1, 15), SKIN_PLACE("detail 3", 11, 2, 15), SKIN_PLACE("detail 4", 11, 3, 15),
    SKIN_PLACE("small part", 12, 0, 17), TATTOO_PLACES("upper", 9, 18), TATTOO_PLACES("leg", 4, 19), TONE_PLACES(4),
};
#define JASON_ALONG 40
#define LUCIA_ALONG 20
#define FACE_PIECES 21
#define FACE_PLACES 56                     /* the most there are */
#define FACE_PLAY_S 10                     /* so long in the game the records have to be there: from then on it is said when they are not */
#define FACE_BLOCK_S 60                    /* and so long an own memory block that an earlier run of Leonida made can take to be found */
#define FACE_WHEN ", seen after a load"
#define FACE_ROW(name, ...) name FACE_WHEN,
#define FACE_SET(name, ...) { name, { __VA_ARGS__ } },
static const char *const OR_JASON[] = { "off" FACE_WHEN, JASON_FACES(FACE_ROW) };      /* the rows' values in messages */
static const char *const OR_LUCIA[] = { "off" FACE_WHEN, LUCIA_FACES(FACE_ROW) };
static const char *const OR_JASON_PART[] = { "as Jason's Look says" FACE_WHEN, "his own" FACE_WHEN, JASON_FACES(FACE_ROW) };
static const char *const OR_LUCIA_PART[] = { "as Lucia's Look says" FACE_WHEN, "her own" FACE_WHEN, LUCIA_FACES(FACE_ROW) };
struct face_set { const char *name; uint64_t v[FACE_NUMBERS]; };
static const struct face_set JASON_SETS[] = { FACE_JASON(FACE_SET) JASON_FACES(FACE_SET) };      /* the first one is the game's own */
static const struct face_set LUCIA_SETS[] = { FACE_LUCIA(FACE_SET) LUCIA_FACES(FACE_SET) };
static const char *const JASON_CFG[] = { NULL, JASON_FACES(JASON_AS) };                          /* in settings.txt */
static const char *const LUCIA_CFG[] = { NULL, LUCIA_FACES(LUCIA_AS) };
static const char *const JASON_HAIR_CFG[] = { NULL, JASON_HAIRS }, *const JASON_BEARD_CFG[] = { NULL, JASON_BEARDS }, *const LUCIA_HAIR_CFG[] = { NULL, LUCIA_HAIRS };
#define FACE_N(l) (int)(sizeof l / sizeof l[0])
enum { FACE_OF_JASON, FACE_OF_LUCIA, FACE_PLAYERS };
enum { LH_HAIR, LH_BEARD, LH_PARTS };      /* looks_hair.h */
static const struct face {
    const char *who;
    const uint32_t *piece; const struct face_place *place; const struct face_set *set; const char *const *cfg;
    int pieces, places, along, sets;
    struct { const char *const *cfg; int n; } part[LH_PARTS];     /* the rows for hair and beard alone: the settings, the first one is the player's own, then one for each set that has a beard; none = no row */
} FACES[FACE_PLAYERS] = {
    { "Jason", JASON_PIECES, JASON_PLACES, JASON_SETS, JASON_CFG, FACE_N(JASON_PIECES), FACE_N(JASON_PLACES), JASON_ALONG, FACE_N(JASON_SETS), { { JASON_HAIR_CFG, FACE_N(JASON_HAIR_CFG) }, { JASON_BEARD_CFG, FACE_N(JASON_BEARD_CFG) } } },
    { "Lucia", LUCIA_PIECES, LUCIA_PLACES, LUCIA_SETS, LUCIA_CFG, FACE_N(LUCIA_PIECES), FACE_N(LUCIA_PLACES), LUCIA_ALONG, FACE_N(LUCIA_SETS), { { LUCIA_HAIR_CFG, FACE_N(LUCIA_HAIR_CFG) } } },
};
_Static_assert(FACE_N(LUCIA_PIECES) <= FACE_PIECES && FACE_N(LUCIA_PLACES) <= FACE_PLACES && FACE_N(JASON_PLACES) <= FACE_PLACES, "faces.h: more places than there is room for");
struct face_seen { int set; uint64_t at[FACE_PLACES], now[FACE_PLACES]; };   /* whose numbers stand there (sets = of more than one), where, and the numbers */
/* this game: the look off and nothing of ours in the face; the same for the hair, the body and the walk; the look whose face went in; a fault was said, one of the hair, of the body, of
   the walk; bad looks at the face in a row, at the body, at the walk; the body is right, and looks at the face since then; the same for the walk; it waits, 2 = and that was said */
static struct { int off, hair_off, body_off, walk_off, in, told, hair_told, body_told, walk_told, looks, body_looks, walk_looks, body_in, body_rest, walk_in, walk_rest, walk_waits; } g_face[FACE_PLAYERS];
static char g_face_why[160];               /* why the last look found no known set */

#include "looks_hair.h"

static uint32_t face_size(const struct face_place *p) { return p->kind <= FACE_OWN ? 8 : 4; }

__attribute__((format(printf, 1, 2))) static int face_no(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt); vsnprintf(g_face_why, sizeof g_face_why, fmt, ap); va_end(ap);
    return -1;
}
static int face_ptr(uint64_t at, uint64_t *p) { return phys_rw(at, p, 8, 0) || *p < 0x10000 || *p >> 47 || *p & 3 ? -1 : 0; }
/* The record of a piece number in one list, as the game looks it up: groups of 16 with a mark for each entry. 0 = not in it. size = that of a record there. */
static uint64_t face_record(uint64_t list, uint32_t number, uint32_t size) {
    struct { uint64_t records; uint32_t groups, used; uint64_t table; uint8_t ready; } h;
    struct { uint8_t mark[16]; struct { uint32_t number, index, next; } e[16]; } g;
    _Static_assert(sizeof g == 0xD0, "a group of the game's piece table");
    if (phys_rw(list + 0x10, &h, 0x19, 0) || h.ready != 1 || !h.groups || h.groups > 1u << 20 || h.groups & (h.groups - 1)) return 0;
    for (uint32_t k = 0, at = number >> 7; k < h.groups && k < 64; k++, at++) {
        int last = 0;
        if (phys_rw(h.table + (uint64_t)(at & (h.groups - 1)) * sizeof g, &g, sizeof g, 0)) return 0;
        for (int i = 0; i < 16; i++) {
            uint64_t r = h.records + (uint64_t)g.e[i].index * size;
            uint32_t own = 0;
            if (g.mark[i] == (number & 0x7F) && g.e[i].number == number) return !phys_rw(r, &own, 4, 0) && own == number ? r : 0;
            last |= g.mark[i] == 0x80;
        }
        if (last) return 0;
    }
    return 0;
}
/* The entry with this key in the small table a record or a state has at +0x30. 0 = none. */
static uint64_t face_entry(uint64_t holder, uint32_t size, uint32_t key) {
    static uint8_t all[256 * 0x18];
    uint64_t table;
    uint16_t n = 0;
    if (face_ptr(holder + 0x30, &table) || phys_rw(holder + 0x38, &n, 2, 0) || !n || n > 256 || phys_rw(table, all, (size_t)n * size, 0)) return 0;
    for (uint32_t i = 0; i < n; i++) if (!memcmp(all + i * size, &key, 4)) return table + i * size;
    return 0;
}
/* The entry of a record that has one of two keys, the game's own or ours. 0 = none, or both: then it is not the game's own and not ours. */
static uint64_t face_either(uint64_t record, uint32_t a, uint32_t b) {
    uint64_t x = face_entry(record, 0x18, a), y = face_entry(record, 0x18, b);
    return x && y ? 0 : x | y;
}
static uint64_t face_at(uint64_t record, const struct face_place *p) {
    struct { uint32_t n, pad; uint64_t at; } names;
    uint64_t state, e = 0;
    uint32_t states = 0;
    if (p->kind == FACE_RECORD) return record + p->key;
    if (p->kind == FACE_VALUE) e = face_entry(record, 0x18, p->key);
    else if (p->kind == FACE_TONE || p->kind == FACE_TONE_KEY) e = face_either(record, SKIN_TONE, SKIN_CLASS);
    else if (p->kind == FACE_TATTOO || p->kind == FACE_TATTOO_KEY) e = face_either(record, TATTOO_KEY, PEDTYPE_KEY);
    if (p->kind == FACE_TONE_KEY || p->kind == FACE_TATTOO_KEY) return e;
    if (p->kind == FACE_VALUE || p->kind == FACE_TONE || p->kind == FACE_TATTOO) return e && !phys_rw(e + 8, &names, sizeof names, 0) && names.n == (uint32_t)p->state + 1 ? names.at + 4 * (uint64_t)p->state : 0;
    if (phys_rw(record + 0xC, &states, 4, 0) || states <= (uint32_t)p->state || states > 64 || face_ptr(record + 0x10, &state)) return 0;
    state += (uint64_t)p->state * 0xB8;
    if (p->kind != FACE_PICTURE) return state + p->key;
    return (e = face_entry(state, 0x10, p->key)) && !face_ptr(e + 8, &e) ? e + 8 : 0;
}
static int face_empty(const struct face_place *p, uint64_t now) { return p->kind == FACE_WORN && !now; }
/* Whose the first so many numbers are: the set. f->sets = nobody's, or of more than one. */
static int face_whose(const struct face *f, const uint64_t *now, int places) {
    int w = 0;
    for (int i = 0; w < f->sets && i < places; i++) if (now[i] != f->set[w].v[f->place[i].n] && !face_empty(&f->place[i], now[i])) { w++; i = -1; }
    return w;
}
/* 0 = all numbers are one person's, or with mix each is one of those we know for its place. Without mix a face is taken
   too when what goes along with it is another one's or of more than one: that goes in last and out first, so an earlier run of Leonida can leave it,
   and so can the game, when it fills a worn piece in the moment the base is written. The addresses are looked up at every
   call: the game may build its lists anew. */
static int face_look(const struct face *f, struct face_seen *s, int mix) {
    uint64_t lists, record[FACE_PIECES] = { 0 }, *now = s->now;
    uint32_t n = 0;
    if (phys_rw(g_base + FACE_LISTS - 4, &n, 4, 0) || !n || n > 16 || face_ptr(g_base + FACE_LISTS, &lists)) return face_no("the game has no piece list yet");
    for (uint32_t i = 0; i < n && !record[0]; i++)
        for (int k = 0; k < f->pieces; k++) if (!(record[k] = face_record(lists + i * 0x30, f->piece[k], 0x58))) break;
    for (int k = 0; k < f->pieces; k++) if (!record[k]) return face_no("%s's piece %08X is not in the game's list", f->who, f->piece[k]);
    for (int i = 0; i < f->places; i++) {
        const struct face_place *p = &f->place[i];
        now[i] = 0;
        s->at[i] = face_at(record[p->piece], p);
        if (!s->at[i] || s->at[i] & 3 || phys_rw(s->at[i], &now[i], face_size(p), 0)) return face_no("%s: not where it should be", p->what);
        if (p->kind == FACE_OWN && now[i]) now[i] -= g_base;      /* a place in our own memory: the numbers have it without the base */
    }
    if ((s->set = face_whose(f, now, f->places)) < f->sets) return 0;
    for (int i = 0; i < f->places; i++) {
        int k = 0;
        while (k < f->sets && now[i] != f->set[k].v[f->place[i].n] && !face_empty(&f->place[i], now[i])) k++;
        if (k == f->sets) return face_no("%s is %llX, not %s's own and not ours: another mod or another version of the game", f->place[i].what, (unsigned long long)now[i], f->who);
    }
    if (mix || face_whose(f, now, f->places - f->along) < f->sets) return 0;      /* s->set is f->sets here */
    return face_no("%s's %d numbers are a mix of two people", f->who, f->places);
}
static int face_write(const struct face_place *p, uint64_t at, uint64_t v) {
    uint64_t back = 0;
    if (p->kind == FACE_OWN && v) v += g_base;
    return phys_rw(at, &v, face_size(p), 1) || phys_rw(at, &back, face_size(p), 0) || back != v ? -1 : 0;
}
/* Which place is the n-th to be written: a set with a tone from the front, one without from the end. So the key says "skin tone" only while a tone
   stands behind it. */
static int face_nth(const struct face *f, int set, int n) {
    const int key = f->places - 1;
    return f->set[set].v[f->place[key].n] == SKIN_TONE ? n : key - n;
}
/* The list the teeth's record leads to has to be there before the record does. One line: "self", and a bit for each part of the model that is hidden (all but two upper and two lower teeth), as the game's own
   record has it (9CB0EAB2, form D9E5EE46). It stays: nobody else reads it. */
static int teeth_ready(const struct face *f, int set) {
    static const uint32_t PARTS[9] = { 0x275822C4u, 0xC7BDEF7Bu, 0x00FCFF0Eu };
    uint32_t back[9];
    int i = 0;
    while (i < f->places && !(f->place[i].kind == FACE_OWN && f->set[set].v[f->place[i].n])) i++;
    if (i == f->places) return 1;
    return g_own && !g_own_gone && !own_gone(g_pid) && !phys_rw(g_base + TOOTH_MASK, (void *)PARTS, sizeof PARTS, 1) && !phys_rw(g_base + TOOTH_MASK, back, sizeof back, 0) && !memcmp(back, PARTS, sizeof PARTS);
}
#define FACE_REFUSED (-2)
/* A game that stands still can be ended all the same, and its page tables are somebody else's memory then: asked before the first and every 16th write. */
static int face_gone(int n) { return n % 16 ? g_own_gone : own_gone(g_pid); }
/* Gives Jason or Lucia the numbers of this set: 0 = they are there already, 1 = written, -1 = not (g_face_why), FACE_REFUSED = not this time: the numbers
   are known, but the game could not be stopped or did not take a write. The game stands still meanwhile, so
   that it never builds anybody from half a set.
   mix: also when they are a mix, which a Leonida that was ended between two of the writes leaves. */
static int face_put(const struct face *f, int set, int mix) {
    struct face_seen s;
    int r, n = 0;
    if (face_look(f, &s, mix)) return -1;
    if (s.set == set) return 0;
    if (!teeth_ready(f, set)) return face_no("our own memory is not in the game");
    if (game_stop()) { face_no("the game could not be stopped for the write"); return FACE_REFUSED; }
    r = face_look(f, &s, mix);
    for (; !r && n < f->places; n++) {
        int i = face_nth(f, set, n);
        if (face_gone(n)) { face_no("the game has closed"); r = FACE_REFUSED; break; }
        if (face_empty(&f->place[i], s.now[i])) continue;
        if (face_write(&f->place[i], s.at[i], f->set[set].v[f->place[i].n])) { face_no("%s could not be written", f->place[i].what); r = FACE_REFUSED; }
    }
    if (r && !own_gone(g_pid)) for (int bad = 0; n-- && !face_gone(n);) {
        int i = face_nth(f, set, n);
        if (face_empty(&f->place[i], s.now[i])) continue;
        if (face_write(&f->place[i], s.at[i], s.now[i]) && !bad++) lg("%s's look: %s NOT put back", f->who, f->place[i].what);
    }
    game_cont();
    if (r) return r;
    lg("%s's look: the numbers of %s are in now, in place of those of %s%s", f->who, f->set[set].name, s.set < f->sets ? f->set[s.set].name : "more than one person", g_play_s ? FACE_WHEN : "");
    return 1;
}
#include "looks_body.h"
#include "looks_walk.h"

/* A row's value: its first setting that is on, as at a start. -1 = one of them is not known. */
static int face_choice(const char *const *cfg, int n) {
    int v = 0;
    for (int k = n - 1; k > 0; k--) { int i = cfg_index(cfg[k]); if (i < 0) return -1; if (g_on[i]) v = k; }
    return v;
}
static int face_get(int who) { return face_choice(FACES[who].cfg, FACES[who].sets); }
static int hair_get(int who, int part) { return face_choice(FACES[who].part[part].cfg, FACES[who].part[part].n); }
/* Whose hair or beard a row's value brings: at 0 that of the look, when its face is in. */
static int hair_whose(int who, int part, int value) { return !FACES[who].part[part].n ? 0 : value > 0 ? value - 1 : g_face[who].in; }
static void hair_wanted(int who, int set[LH_PARTS]) { for (int p = 0; p < LH_PARTS; p++) set[p] = hair_whose(who, p, hair_get(who, p)); }
/* The body of the person whose face is in: 1 = it is there, 0 = not yet, -1 = not (g_body_why). Once it is right it is looked at with every fourth look at the face
   only, or when the game has read its files again (fresh). */
#define BODY_REST 4
static int body_check(int who, int fresh) {
    int in = g_face[who].in;
    if (g_face[who].body_off && !in) return 1;
    if (g_face[who].body_in && !fresh && ++g_face[who].body_rest % BODY_REST) return 1;
    int r = body_put(who, in), late = check_late(&g_face[who].body_looks, (in ? r < 0 : r == -1) && g_play_s >= FACE_PLAY_S, 3);
    g_face[who].body_in = r >= 0;
    if (!in) g_face[who].body_off = r >= 0 || late;        /* as the face: numbers nobody knows are left alone, a refused write is tried again */
    if (in && late && !g_face[who].body_told++) lg("%s's look: the body of %s not in: %s", FACES[who].who, FACES[who].set[in].name, g_body_why);
    return r >= 0 ? 1 : late ? -1 : 0;
}
/* walk_put, and once in the log when it has to wait: that is no fault, it is tried with every look at the face. */
static int walk_try(int who, int set) {
    int r = walk_put(who, set);
    if (r != WALK_LATER) g_face[who].walk_waits = 0;
    else if (!g_play_s) g_face[who].walk_waits = 1;
    else if (g_face[who].walk_waits < 2) g_face[who].walk_waits = 2, lg("%s's walk: %s waits for a load. At the latest it comes with the next start of the game", FACES[who].who, walk_of(who, set) ? "the look's" : "the own one");
    return r;
}
/* While it waits and there is no player, in a load, it is tried every 50 ms: until he is made again nobody uses his walk. */
static void walk_early(void) {
    uint64_t ped;
    if (!g_face[FACE_OF_JASON].walk_waits && !g_face[FACE_OF_LUCIA].walk_waits) return;
    if (g_own_gone || !g_play_s || phys_rw(g_base + PLAYER_PED, &ped, 8, 0) || ped) return;
    for (int who = 0; !g_own_gone && who < FACE_PLAYERS; who++) if (g_face[who].walk_waits) walk_try(who, g_face[who].in);
}
/* The same for the walk (g_walk_why). With the look off CHECK has a line of its own as long as the look's walk is still in. */
static int walk_check(int who, int fresh) {
    int in = g_face[who].in;
    if (g_face[who].walk_off && !in) return 1;
    if (g_face[who].walk_in && !fresh && ++g_face[who].walk_rest % BODY_REST) return 1;
    const char *row = who == FACE_OF_JASON ? "Jason's Look" : "Lucia's Look";
    int r = walk_try(who, in), late = check_late(&g_face[who].walk_looks, (r == -1 || (in && r == FACE_REFUSED)) && g_play_s >= FACE_PLAY_S, 3);
    g_face[who].walk_in = r >= 0;
    if (!in) g_face[who].walk_off = r >= 0 || late;
    if (!in && r == WALK_LATER) check_value(row, CHECK_WAITS, "off, but not yet the walk: %s", g_walk_why);
    else check_none(row);
    if (in && late && !g_face[who].walk_told++) lg("%s's look: the walk of %s not in: %s", FACES[who].who, FACES[who].set[in].name, g_walk_why);
    return r >= 0 ? 1 : late ? -1 : 0;
}
static int face_set(int who, int v) {
    int set[LH_PARTS];
    g_face[who].off = g_face[who].hair_off = g_face[who].body_off = g_face[who].walk_off = g_face[who].body_in = g_face[who].walk_in = g_face[who].told = g_face[who].hair_told = g_face[who].body_told = g_face[who].walk_told = 0;   /* face_tick does it later when the list is not there yet */
    int r = face_put(&FACES[who], v, 1);                   /* a mix is mended only here, when the player switches: it could be another mod's */
    if (r >= 0 || !v) {                                    /* what does not go in face_check says */
        g_face[who].in = v;
        hair_wanted(who, set); hair_put(who, set);
        if (body_put(who, v) < 0 && !v && g_play_s) lg("%s's look: off, but the body was not changed: %s", FACES[who].who, g_body_why);
        g_face[who].walk_waits = 0;
        int w = walk_try(who, v);
        if (w < 0 && w != WALK_LATER && !v && g_play_s) lg("%s's look: off, but the walk was not changed: %s", FACES[who].who, g_walk_why);
    }
    if (r >= 0 || !g_play_s) return 0;
    lg("%s's look row: %s%s", FACES[who].who, v ? "" : "off, but nothing was changed: ", g_face_why);
    return v ? -1 : 0;                                     /* off is taken in any case: else the row could never leave a look that does not go in */
}
static int hair_set(int who, int part, int v) {
    int set[LH_PARTS];
    g_face[who].hair_off = g_face[who].hair_told = 0;
    hair_wanted(who, set);
    set[part] = hair_whose(who, part, v);
    if (hair_put(who, set) >= 0) return 0;                 /* the block is not there yet: face_tick does it */
    lg("%s: %s not in: %s", FACES[who].who, hair_text(who, set), g_hair_why);
    return v > 1 ? -1 : 0;
}
static int jar_get(void) { return face_get(FACE_OF_JASON); }
static int jar_set(int v) { return face_set(FACE_OF_JASON, v); }
static int lur_get(void) { return face_get(FACE_OF_LUCIA); }
static int lur_set(int v) { return face_set(FACE_OF_LUCIA, v); }
static int jhr_get(void) { return hair_get(FACE_OF_JASON, LH_HAIR); }
static int jhr_set(int v) { return hair_set(FACE_OF_JASON, LH_HAIR, v); }
static int jbr_get(void) { return hair_get(FACE_OF_JASON, LH_BEARD); }
static int jbr_set(int v) { return hair_set(FACE_OF_JASON, LH_BEARD, v); }
static int lhr_get(void) { return hair_get(FACE_OF_LUCIA, LH_HAIR); }
static int lhr_set(int v) { return hair_set(FACE_OF_LUCIA, LH_HAIR, v); }
static void face_new_game(void) { memset(&g_face, 0, sizeof g_face); }
/* The hair and beard that the rows want now, and their CHECK lines: 1 = they are in or none are wanted, 0 = the own memory block is not in the
   game yet, -1 = not (g_hair_why). */
static int hair_check(int who, const int set[LH_PARTS]) {
    const struct face *f = &FACES[who];
    int any = set[LH_HAIR] || set[LH_BEARD], rows = 0;
    for (int p = 0; p < LH_PARTS; p++) { int v = hair_get(who, p); if (v > rows) rows = v; }      /* 1 = his or her own, more = somebody else's */
    int r = any || !g_face[who].hair_off ? hair_put(who, set) : 1;
    if (!any) {
        g_face[who].hair_off = r > 0 || (r == -2 && !rows) || (!r && g_play_s >= FACE_BLOCK_S);
        if (!rows || (!r && !g_own_pending)) r = 1;        /* nobody asks for the line, or without the block nothing of ours is there */
    }
    const char *why = r < 0 ? g_hair_why : "Leonida's memory block is not in the game";
    for (int p = 0; p < LH_PARTS; p++) {
        int v = hair_get(who, p);
        if (v < 1) continue;
        if (r > 0) check_value(f->part[p].cfg[v], CHECK_OK, "%s: %u pieces drawn", hair_text(who, set), hair_done());
        else check_value(f->part[p].cfg[v], r || !g_own_pending ? CHECK_WRONG : CHECK_WAITS, "not in: %s", why);
    }
    if (r < 0 && !g_face[who].hair_told++) {
        lg("%s: %s not in: %s", f->who, hair_text(who, set), why);
        if (rows > 1) notify("%s's hair and beard: not switched on (see payload.log)", f->who);
    }
    return r;
}
/* The game may read its files again and with them its own numbers, so with a row on they are looked at again and again. With the
   row off until they are the own ones: an earlier run of Leonida may have left another face. */
static void face_check(int who) {
    const struct face *f = &FACES[who];
    int want = face_get(who), r = 0, set[LH_PARTS];
    if (want < 0) return;
    if (want || !g_face[who].off) r = face_put(f, want, 0);
    if (r >= 0 || !want) g_face[who].in = want;
    int late = check_late(&g_face[who].looks, (want ? r < 0 : r == -1) && g_play_s >= FACE_PLAY_S, 3);
    if (!want) g_face[who].off |= r >= 0 || late;          /* numbers nobody knows are left alone, a refused write is tried again */
    /* started again while the list is away: whose face is in is not known yet, so the hair an earlier run chose stays until it is */
    if (want && r < 0 && !g_face[who].in && !late && hair_chosen(who)) return;
    hair_wanted(who, set);
    int hair = hair_check(who, set), body = r >= 0 || !want ? body_check(who, r > 0) : 0, walk = r >= 0 || !want ? walk_check(who, r > 0) : 0;
    if (!want) return;
    if (r >= 0) {
        const char *of = f->set[want].name;
        if (hair > 0 && body > 0 && walk < 0) check_value(f->cfg[want], CHECK_WRONG, "all %d numbers are those of %s, but not the walk: %s", f->places, of, g_walk_why);
        else if (hair > 0 && body > 0) check_value(f->cfg[want], walk ? CHECK_OK : CHECK_WAITS, "all %d numbers are those of %s%s%s; %s: %u pieces drawn", f->places, of, body_of(who, want) ? ", the body too" : "",
                                                  !walk ? ", not yet the walk" : walk_of(who, want) ? ", the walk too" : "", hair_text(who, set), hair_done());
        else if (hair > 0) check_value(f->cfg[want], body ? CHECK_WRONG : CHECK_WAITS, "all %d numbers are those of %s, but not the body: %s", f->places, of, g_body_why);
        else check_value(f->cfg[want], hair || !g_own_pending ? CHECK_WRONG : CHECK_WAITS, "all %d numbers are those of %s, but not the hair: %s", f->places, of, hair ? g_hair_why : "Leonida's memory block is not in the game");
        return;
    }
    if (!late) return;                                     /* the list is away for a moment while the game reads its files or closes */
    check_value(f->cfg[want], CHECK_WRONG, "not in: %s", g_face_why);
    if (g_face[who].told) return;
    g_face[who].told = 1;
    lg("%s's look: %s not in: %s", f->who, f->set[want].name, g_face_why);
    notify("%s's look: not switched on (see payload.log)", f->who);
}
static int face_on(int who) { return face_get(who) > 0 || hair_get(who, LH_HAIR) > 1 || hair_get(who, LH_BEARD) > 1; }      /* a row brings something of somebody else */
/* At the start: the hook is in the own block. Also with every row off while an earlier run's hook is in the game: it has to be found to take the hair out. */
static int looks_need_block(void) { return face_on(FACE_OF_JASON) || face_on(FACE_OF_LUCIA) || live_state(gLH, N_LINES(gLH)) == 1; }
/* One player a second, in turn: a look is 180 to 220 reads, every fourth one 130 to 160 more for the body and about 30 for the walk, and no button is looked at meanwhile. */
static void face_tick(void) {
    static int last;
    for (int k = 1; k <= FACE_PLAYERS; k++) {
        int who = (last + k) % FACE_PLAYERS;
        if (g_face[who].off && g_face[who].hair_off && g_face[who].body_off && g_face[who].walk_off && !face_on(who)) continue;
        last = who;
        face_check(who);
        return;
    }
}
/* Every 50 ms until there is a player: the numbers have to be in before the game builds them for the first time. Later only a walk that waits. */
static void face_early(void) {
    for (int who = 0; !g_play_s && !g_own_gone && who < FACE_PLAYERS; who++) if (face_on(who)) face_check(who);
    walk_early();
}
#endif
