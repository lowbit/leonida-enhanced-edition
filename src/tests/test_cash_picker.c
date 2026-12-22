/* needs: HAS_CASH */
#include <assert.h>
#include <stdio.h>
#include "cash_picker.h"

enum { HEAP = 0x1000, CTRL = 0x1040, STEP = 0x1100, CTRL_CLASS = 12, STEP_CLASS = 15 };
static uint8_t heap[0x150];
static int fail, reads;
static struct ca_pick pick;
static struct ca_vm vm = { HEAP, sizeof heap, { CTRL_CLASS, STEP_CLASS } };

static int read_snapshot(uint64_t at, void *dst, size_t n) {
    assert(at >= HEAP && at - HEAP <= sizeof heap - n);
    if (++reads == fail) return -1;
    memcpy(dst, heap + at - HEAP, n);
    return 0;
}

static void put32(size_t at, int32_t x) { memcpy(heap + at - HEAP, &x, 4); }

static int parse(void) {
    reads = 0;
    return ca_read_atm(read_snapshot, &vm, CTRL, &pick);
}

static void money(int32_t wallet, int32_t wallet_room, int32_t bank, int32_t bank_room) {
    put32(CTRL + 0x50, wallet);
    put32(CTRL + 0x54, wallet_room);
    put32(CTRL + 0x58, bank);
    put32(CTRL + 0x5C, bank_room);
}

/* the presses a step takes, when every one does what it should: never past the goal, and the goal in the end */
static void step(int64_t by, int32_t want, int presses) {
    int64_t goal = pick.amount + by;
    struct ca_pick p = pick;
    if (goal < p.min) goal = p.min;
    if (goal > p.max) goal = p.max;
    assert(goal == want);
    int dir = want > p.amount ? 1 : -1, n = 0;
    for (; p.amount != want; n++) {
        int32_t from = p.amount, size = CA_SIZES[ca_size(&p, want)];
        assert(n < 50 && !ca_made(&p, from, dir, size));
        p.amount = from + dir * size;                       /* the game's own bounds */
        if (p.amount > p.max) p.amount = p.max;
        if (p.amount < p.min) p.amount = p.min;
        assert(ca_made(&p, from, dir, size) == 1 && (want - p.amount) * dir >= 0);
        struct ca_pick q = p;
        q.amount = from + dir;
        assert(size == 1 || p.amount == q.amount || ca_made(&q, from, dir, size) == 2);
        q.amount = from - dir;
        assert(ca_made(&q, from, dir, size) == -1);
        q.amount = from + dir * (size + 1);
        assert(ca_made(&q, from, dir, size) == -1);
    }
    assert(n == presses);
}

/* a module with 700 classes at 0x20000, its table at 0x20100 */
enum { MODULE = 0x20000, TABLE = 0x20100, CLASSES = 700, VTABLE = 0x77 };
static uint8_t module[0x100 + CLASSES * CA_REC];

static int read_module(uint64_t at, void *dst, size_t n) {
    if (at < MODULE || at - MODULE > sizeof module - n) return -1;
    memcpy(dst, module + at - MODULE, n);
    return 0;
}

static void test_classes(void) {
    const struct ca_cls c = { 0x1122334455667788ull, 0x99AABBCCu, 400, 0x80, "test" };
    uint64_t q = VTABLE;
    uint32_t n = CLASSES;
    struct ca_mod m;
    memcpy(module, &q, 8); memcpy(module + 0x28, &n, 4); q = TABLE; memcpy(module + 0x30, &q, 8);
    for (uint32_t i = 0; i < CLASSES; i++) {
        uint8_t *r = module + 0x100 + i * CA_REC;
        uint16_t size = 0x80;
        q = MODULE;
        memcpy(r + 0x1C, &i, 4); memcpy(r + 0x50, &q, 8); memcpy(r + 0x70, &size, 2);
    }
    assert(ca_mod_of(read_module, VTABLE, TABLE + 5 * CA_REC, &m) && m.base == MODULE && m.count == CLASSES);
    assert(!ca_mod_of(read_module, VTABLE, TABLE + 5 * CA_REC + 8, &m));
    assert(!ca_mod_of(read_module, VTABLE + 1, TABLE + 5 * CA_REC, &m));
    assert(ca_mod_read(read_module, VTABLE, MODULE, &m) && !ca_cls_find(read_module, &m, &c));
    uint8_t *r = module + 0x100 + 395 * CA_REC;           /* five classes fewer before it than last time */
    memcpy(r + 0x10, &c.h1, 8); memcpy(r + 0x18, &c.h2, 4);
    assert(ca_cls_find(read_module, &m, &c) == TABLE + 395 * CA_REC);
    r[0x6C] = CA_FINALIZER;
    assert(ca_cls_find(read_module, &m, &c) == 1);
    r[0x6C] = 0; r[0x70] = 0x88;
    assert(ca_cls_find(read_module, &m, &c) == 1);
}

/* BuckMe's own rule (script code 0xD5071), limit = the smallest of the game's limits */
static int32_t buckme_moves(int32_t amount, int32_t step, int dir, int32_t limit) {
    int32_t near = amount % 100 < 50 ? amount - amount % 100 : amount + 100 - amount % 100;
    if (dir > 0) amount = amount >= limit - step ? limit : (near > limit ? limit : near) + step;
    else amount = amount < step ? 100 : near - step;
    return amount > limit ? limit : amount < 100 ? 100 : amount;
}

static uint8_t phone[0x400];
static int read_phone(uint64_t at, void *dst, size_t n) {
    assert(at >= HEAP && at - HEAP <= sizeof phone - n);
    memcpy(dst, phone + at - HEAP, n);
    return 0;
}
static void phone32(size_t at, uint32_t x) { memcpy(phone + at, &x, 4); }

static void test_buckme(void) {
    enum { VIEW = 0x240, SHOWN = 0x300 };
    const struct ca_vm v = { HEAP, sizeof phone, { 0, 0, 21, 22 } };
    struct ca_pick p;
    phone32(0, 21); phone32(0x08, 1); phone32(0x88, HEAP + VIEW); phone32(0xE0, 1); phone32(0x11C, 25640);
    phone32(0x1CC, 1250); phone32(0x1FC, 0x100); phone32(0x230, 0x10);
    phone32(VIEW + 0xA0, HEAP + SHOWN); phone32(SHOWN, 22); phone32(SHOWN + 8, 1250);
    assert(ca_read_buckme(read_phone, &v, HEAP, &p) && p.kind == CA_BUCKME && p.amount == 1250 && p.max == 25640);
    assert(p.obj == HEAP && p.shown == HEAP + SHOWN);
    /* each of these alone is not an open amount page */
    static const struct { uint16_t at; uint32_t bad; } BAD[] = {
        { 0, 20 }, { 0x08, 0 }, { 0x88, 0 }, { 0x88, HEAP + 0x3F8 }, { 0xDC, 7 }, { 0xE0, 0 }, { 0x11C, 99 }, { 0x11C, 1249 },
        { 0x11C, CA_MAX_AMT + 1 }, { 0x1C8, 10001 }, { 0x1CC, 1300 }, { 0x1E8, 0x101 }, { 0x1FC, 0x101 }, { 0x1FC, 0 },
        { 0x230, 0xFFEF }, { VIEW + 0xA0, 0 }, { SHOWN, 21 }, { SHOWN + 8, 1200 },
    };
    for (size_t i = 0; i < sizeof BAD / sizeof BAD[0]; i++) {
        uint32_t was;
        memcpy(&was, phone + BAD[i].at, 4);
        phone32(BAD[i].at, BAD[i].bad);
        assert(!ca_read_buckme(read_phone, &v, HEAP, &p));
        phone32(BAD[i].at, was);
    }
    assert(ca_read_buckme(read_phone, &v, HEAP, &p));
    /* every step from every amount, at a round and an odd limit: what the game makes of it is accepted, a move nobody
       asked for is not */
    static const int32_t limits[] = { 100, 25640, 1000000 };
    for (size_t l = 0; l < 3; l++) for (int32_t amount = 100; amount <= limits[l]; amount += amount < 30000 ? 10 : 9990)
        for (int k = 0; k < 6; k++) {
            int32_t size = CA_SCREENS[CA_BUCKME].step[k / 2], dir = k & 1 ? -1 : 1;
            p.amount = buckme_moves(amount, size, dir, limits[l]);
            assert(ca_made(&p, amount, dir, size) == (p.amount != amount));
            p.amount = amount + 2 * dir * size;
            assert(ca_made(&p, amount, dir, size) == -1);
            p.amount = amount - dir;
            assert(ca_made(&p, amount, dir, size) == -1);
        }
}

static void test_typed(void) {
    static const struct { const char *text; int32_t v; } T[] = {
        { "1234", 1234 }, { "0", 0 }, { "0020", 20 }, { "999999999", 999999999 }, { "", -1 }, { "1234567890", -1 },
        { "12.5", -1 }, { "-5", -1 }, { "1 000", -1 }, { "20,000", -1 }, { "$20", -1 }, { "abc", -1 },
    };
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) {
        uint16_t w[CA_DIGITS + 1] = {0};
        for (size_t j = 0; j <= CA_DIGITS && T[i].text[j]; j++) w[j] = (uint8_t)T[i].text[j];
        assert(ca_typed(w) == T[i].v);
    }
}

int main(void) {
    put32(CTRL, CTRL_CLASS);
    put32(CTRL + 0x48, STEP);
    put32(CTRL + 0x80, 0x101);
    put32(STEP, STEP_CLASS);
    put32(STEP + 0x20, 0x10101);
    put32(CTRL + 0x64, 4);                                 /* the withdrawal read on the console on 2026-12-21 */
    money(0, 20000, 44144, 1955856);
    put32(CTRL + 0x68, 100);
    put32(CTRL + 0x70, 44144);
    put32(STEP + 0x30, 100);
    assert(parse() && pick.amount == 100 && pick.max == 20000 && pick.min == 10);
    assert(pick.shown == STEP && !pick.dir && !pick.last);
    struct ca_pick first = pick;
    assert(ca_same_picker(&first, &pick));
    step(1, 101, 1); step(-1, 99, 1); step(100, 200, 1); step(-100, 10, 1); step(1000, 1100, 1); step(-1000, 10, 1);
    step(1000000, 20000, 2); step(INT32_MAX, 20000, 2); step(0, 100, 0); step(1134, 1234, 9); step(19899, 19999, 36);
    put32(CTRL + 0x68, 19999); put32(STEP + 0x30, 19999);
    assert(parse()); step(1000, 20000, 1); step(1, 20000, 1);
    put32(CTRL + 0x68, 20000); put32(STEP + 0x30, 20000);
    assert(parse()); step(1000, 20000, 0); step(-1000, 19000, 1);
    put32(CTRL + 0x68, 20001); put32(STEP + 0x30, 20001);
    assert(!parse());                                     /* above the game's own limit: not understood */

    put32(CTRL + 0x64, 2);                                 /* deposit: the wallet, or the room in the account */
    money(2000, 18000, 42144, 1957856);
    put32(CTRL + 0x68, 2000);
    assert(!parse());
    put32(STEP + 0x38, 2000);
    assert(parse() && pick.max == 2000 && !ca_same_picker(&first, &pick));
    money(2000, 18000, 1999500, 500);
    assert(!parse());
    money(7, 19993, 0, 2000000);
    put32(CTRL + 0x68, 7); put32(STEP + 0x38, 7);
    assert(parse() && pick.min == 7 && pick.max == 7); step(1000, 7, 0); step(-1000, 7, 0);
    put32(CTRL + 0x64, 1);
    assert(!parse());

    put32(CTRL + 0x64, 4);
    money(0, 20000, 44144, 1955856);
    put32(CTRL + 0x68, 100); put32(STEP + 0x30, 99);
    assert(!parse());                                      /* what is shown and what is counted differ */
    put32(STEP + 0x30, 100);
    put32(STEP + 0x20, 1);
    assert(!parse());
    put32(STEP + 0x20, 0x10101); put32(CTRL + 0x80, 1);
    assert(!parse());
    put32(CTRL + 0x80, 0x101);
    for (fail = 1; fail <= 2; fail++) assert(!parse());
    fail = 0;
    put32(STEP, 16);
    assert(!parse());
    put32(STEP, STEP_CLASS);
    put32(CTRL + 0x48, STEP + 0x18);
    assert(!parse() && reads == 1);
    put32(CTRL + 0x48, CTRL + 8);
    assert(!parse() && reads == 1);
    struct ca_vm end = { UINT64_MAX - 7, 16, { 0 } };
    assert(!ca_fits(&end, UINT64_MAX - 7, 8) && !ca_fits(&vm, HEAP + 1, 4));
    test_classes();

    struct ca_buttons buttons = {0};
    assert(ca_input(&buttons, CA_RIGHT, 0, 0, 0, 0) == 1);
    assert(!ca_input(&buttons, CA_RIGHT, 0, 0, 319, 0));
    assert(ca_input(&buttons, CA_RIGHT, 0, 0, 320, 0) == 1);
    assert(!ca_input(&buttons, CA_RIGHT, 0, 0, 394, 0));
    assert(!ca_input(&buttons, CA_RIGHT, 0, 0, 395, 1));
    assert(ca_input(&buttons, CA_RIGHT, 0, 0, 396, 0) == 1);
    assert(ca_input(&buttons, CA_LEFT, 0, 0, 405, 0) == -1);
    assert(ca_input(&buttons, CA_L1, 0, 0, 500, 0) == -2);
    assert(ca_input(&buttons, CA_R1, 0, 0, 600, 0) == 2);
    assert(!ca_input(&buttons, CA_LEFT | CA_RIGHT, 0, 0, 700, 0));
    assert(!ca_input(&buttons, CA_LEFT | CA_L1, 0, 0, 750, 0));
    assert(!ca_input(&buttons, 0, 99, 0, 800, 0));
    assert(ca_input(&buttons, 0, 100, 0, 810, 0) == -3);
    assert(ca_input(&buttons, 0, 60, 0, 1130, 0) == -3);
    assert(!ca_input(&buttons, 0, 59, 0, 1250, 0));
    assert(ca_input(&buttons, 0, 0, 255, 1300, 0) == 3);
    assert(!ca_input(&buttons, 0, 255, 255, 1350, 0));
    assert(!ca_input(&buttons, CA_R1, 0, 255, 1400, 0));
    assert(!ca_others(CA_MASK, 128) && !ca_others(0, 128 + CA_STICK) && !ca_others(0, 128 - CA_STICK));
    assert(ca_others(0x4000, 128) && ca_others(CA_R2 | 0x40, 128) && ca_others(0, 255) && ca_others(0, 0));
    assert(ca_input(&buttons, CA_R1, 0, 0, 1500, 0) == 2);
    ca_input_end(&buttons);
    assert(!ca_input(&buttons, CA_R1, 0, 0, 1000000, 0) && !ca_input(&buttons, 0, 0, 0, 1000010, 0));
    assert(ca_input(&buttons, CA_R1, 0, 0, 1000020, 0) == 2);
    test_buckme();
    test_typed();
    puts("ATM and BuckMe pickers, step bounds and control tests passed");
    return 0;
}
