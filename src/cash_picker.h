#ifndef LEONIDA_CASH_PICKER_H
#define LEONIDA_CASH_PICKER_H
#include "data_cash.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* The game's cash screens as the UI scripts keep them, in 01.003.001 and 01.002.001. The offsets and rules of the ATM and
   of BuckMe come from their own script code (UI module, dumps of 2026-12-21 and 12-24): the same in both. Every object is read in full and
   an inconsistent snapshot is refused before any input is handled. */
#define CA_MAX_AMT 100000000

typedef int (*ca_reader)(uint64_t, void *, size_t);

static uint16_t ca_u16(const uint8_t *b, size_t o) { uint16_t v; memcpy(&v, b + o, 2); return v; }
static uint32_t ca_u32(const uint8_t *b, size_t o) { uint32_t v; memcpy(&v, b + o, 4); return v; }
static int32_t ca_i32(const uint8_t *b, size_t o) { int32_t v; memcpy(&v, b + o, 4); return v; }
static uint64_t ca_u64(const uint8_t *b, size_t o) { uint64_t v; memcpy(&v, b + o, 8); return v; }
static int32_t ca_min(int32_t a, int32_t b) { return a < b ? a : b; }

/* ---- script classes. A module keeps its class records in one table: 0x88 bytes each, +0x10 / +0x18 hash (the top
   half of the second word is the record's own number), +0x50 the module, +0x6C flags, +0x70 object size without the
   class word. Module: +0x00 vtable, +0x28 number of classes, +0x30 the table. An update moves the records and their
   numbers; the hash stays, so a class is found by it, from its last known number outward. */
#define CA_REC 0x88u
#define CA_NEAR 256u                      /* records to either side of the last known number */
#define CA_FINALIZER 0x80u                /* flag: 01.003.001 makes it on a path asm/cash_alloc.asm does not see */
enum { CA_C_ATM, CA_C_ATM_STEP, CA_C_BM, CA_C_BM_AMT, CA_NCLS };
struct ca_cls { uint64_t h1; uint32_t h2, number; uint16_t size; const char *name; };
static const struct ca_cls CA_CLS[CA_NCLS] = {
    [CA_C_ATM]      = { 0x5595AE7A62A51C7Bull, 0x5B70DEA0u, CA_N_ATM, 0x80, "ATM" },
    [CA_C_ATM_STEP] = { 0x32841824BD58CAB9ull, 0x7C66D4A4u, CA_N_ATM_STEP, 0x38, "ATM amount" },
    [CA_C_BM]       = { 0x8773A166A2C2B15Dull, 0x5B5F74D8u, CA_N_BM, 0x230, "BuckMe" },
    [CA_C_BM_AMT]   = { 0x8E8AB88E6AF73A5Dull, 0x244E43D5u, CA_N_BM_AMT, 0x28, "BuckMe amount" },
};
struct ca_mod { uint64_t base, table; uint32_t count; };

static int ca_mod_read(ca_reader rd, uint64_t vtable, uint64_t base, struct ca_mod *m) {
    uint8_t h[0x38];
    if (!base || (base & 0xFFFF) || rd(base, h, sizeof h) || ca_u64(h, 0) != vtable) return 0;
    m->base = base; m->count = ca_u32(h, 0x28); m->table = ca_u64(h, 0x30);
    return m->count && m->count < 0x10000 && m->table > base && !(m->table & 7);
}
/* the module of a class record, if p is one */
static int ca_mod_of(ca_reader rd, uint64_t vtable, uint64_t p, struct ca_mod *m) {
    uint8_t r[0x58];
    if ((p & 7) || rd(p, r, sizeof r)) return 0;
    uint32_t number = ca_u32(r, 0x1C);
    return ca_u64(r, 0x50) < p && ca_mod_read(rd, vtable, ca_u64(r, 0x50), m) && number < m->count &&
           m->table + (uint64_t)number * CA_REC == p;
}
/* 0 = not in this module, 1 = found but another layout than the one known here (never used) */
static uint64_t ca_cls_find(ca_reader rd, const struct ca_mod *m, const struct ca_cls *c) {
    uint8_t r[CA_REC];
    uint32_t from = c->number > CA_NEAR ? c->number - CA_NEAR : 0;
    for (uint32_t i = from; i < m->count && i <= c->number + CA_NEAR; i++) {
        uint64_t at = m->table + (uint64_t)i * CA_REC;
        if (rd(at, r, sizeof r)) return 0;
        if (ca_u64(r, 0x10) != c->h1 || ca_u32(r, 0x18) != c->h2) continue;
        if (ca_u32(r, 0x1C) != i || ca_u64(r, 0x50) != m->base) return 0;
        return (ca_u32(r, 0x6C) & CA_FINALIZER) || ca_u16(r, 0x70) != c->size ? 1 : at;
    }
    return 0;
}

/* ---- an open amount picker */
enum { CA_ATM, CA_BUCKME };
struct ca_screen { const char *name; int32_t step[3]; };   /* D-pad Left / Right, L1 / R1, L2 / R2 */
static const struct ca_screen CA_SCREENS[] = {
    [CA_ATM]    = { "ATM", { 1, 100, 1000 } },
    [CA_BUCKME] = { "BuckMe", { 100, 1000, 10000 } },
};
struct ca_vm { uint64_t heap, size, cls[CA_NCLS]; };
struct ca_pick {
    uint64_t obj, shown;                  /* the screen's object; the object that shows the amount */
    int kind;                             /* CA_ATM, CA_BUCKME */
    int mode;                             /* ATM: 4 withdraw, 2 deposit */
    int32_t amount, min, max;
    int32_t step;                         /* BuckMe: the size of the game's own last step, 0 = at rest */
    int32_t dir, last;                    /* ATM: the way the game counts now (0 = no key down) and the time of its last step */
};

static int ca_fits(const struct ca_vm *vm, uint64_t obj, size_t n) {
    return vm->heap && !(obj & 7) && vm->size <= UINT64_MAX - vm->heap &&
           obj >= vm->heap && vm->size >= n && obj - vm->heap <= vm->size - n;
}

/* ATM controller: +0x48 its amount widget, +0x50 cash in the wallet, +0x54 room in the wallet, +0x58 bank balance,
   +0x5C room in the account, +0x64 mode, +0x68 amount, +0x80 / +0x81 open and active. The widget shows a withdrawal
   at +0x30 and a deposit at +0x38, and that is what Confirm pays; +0x20 is on, +0x21 / +0x22 are its arrows. The game
   keeps every step between min(10, max) and max; so do we.
   Its step rule (script code 0x1EA297, in 01.002.001 0x1E99B6, every frame while the amount has the focus): another direction than +0x78 sets
   +0x78, +0x6C = now, +0x74 = 0 and +0x7C = 200 (no key: +0x6C = 0, done). With a key down, and +0x74 = 0 or more than
   +0x7C ms ago, the amount moves by $1, or by CA_SIZES[seconds since +0x6C] once that is half a second, up to the
   limits; it goes on screen, and +0x74 = now. */
#define CA_AT_AMOUNT 0x68
#define CA_AT_SINCE 0x6C
#define CA_AT_LAST 0x74
#define CA_AT_DIR 0x78
static const int32_t CA_SIZES[] = { 1, 1, 1, 10, 100, 1000, 10000 };
#define CA_NSIZES (int)(sizeof CA_SIZES / sizeof CA_SIZES[0])
static int ca_read_atm(ca_reader rd, const struct ca_vm *vm, uint64_t obj, struct ca_pick *o) {
    uint8_t c[0x88], s[0x40];
    if (!vm->cls[CA_C_ATM] || !vm->cls[CA_C_ATM_STEP] || !ca_fits(vm, obj, sizeof c) ||
        rd(obj, c, sizeof c) || ca_u64(c, 0) != vm->cls[CA_C_ATM]) return 0;
    uint64_t step = ca_u64(c, 0x48);
    if (!ca_fits(vm, step, sizeof s) || (step < obj + sizeof c && obj < step + sizeof s) ||
        rd(step, s, sizeof s) || ca_u64(s, 0) != vm->cls[CA_C_ATM_STEP]) return 0;
    if (!(c[0x80] & c[0x81] & 1) || !(s[0x20] & 1) || !((s[0x21] | s[0x22]) & 1)) return 0;
    uint32_t mode = ca_u32(c, 0x64);
    if (mode != 2 && mode != 4) return 0;
    int32_t max = mode == 4 ? ca_min(ca_i32(c, 0x54), ca_i32(c, 0x58)) : ca_min(ca_i32(c, 0x50), ca_i32(c, 0x5C));
    int32_t min = ca_min(10, max), amount = ca_i32(c, CA_AT_AMOUNT);
    if (min < 0 || max > CA_MAX_AMT || amount < min || amount > max || ca_i32(s, mode == 4 ? 0x30 : 0x38) != amount) return 0;
    *o = (struct ca_pick){ .obj = obj, .shown = step, .kind = CA_ATM, .mode = (int)mode, .amount = amount, .min = min, .max = max,
                           .dir = ca_i32(c, CA_AT_DIR), .last = ca_i32(c, CA_AT_LAST) };
    return 1;
}

/* BuckMe controller: +0x08 active, +0x88 its view (+0xA0 the amount shown: another object, +0x08), +0x11C cash that can
   be sent, +0x1C8 step size, +0x1CC amount, +0x230 bit 4 the amount page is up. +0xDC, +0xE0 and +0x1FC tell that page
   from the app's others (from hq-cash-control). A press adds 100 to the step (at most 10,000), a timer sets it back to 0
   after 300 ms, and the game moves the amount by it, to whole hundreds and never past its own limits. */
#define CA_BM_UNIT 100
#define CA_BM_STEP 0x1C8
static int ca_read_buckme(ca_reader rd, const struct ca_vm *vm, uint64_t obj, struct ca_pick *o) {
    uint8_t c[0x238], s[0x10];
    uint64_t shown = 0;
    if (!vm->cls[CA_C_BM] || !vm->cls[CA_C_BM_AMT] || !ca_fits(vm, obj, sizeof c) ||
        rd(obj, c, sizeof c) || ca_u64(c, 0) != vm->cls[CA_C_BM]) return 0;
    if (c[0x08] != 1 || !(ca_u16(c, 0x230) & 0x10) || ca_u32(c, 0xDC) != 0 || ca_u32(c, 0xE0) != 1 || c[0x1E9] ||
        ca_u32(c, 0x1FC) != 0x100) return 0;
    uint64_t view = ca_u64(c, 0x88);
    if (!ca_fits(vm, view, 0xA8) || rd(view + 0xA0, &shown, 8) || !ca_fits(vm, shown, sizeof s) ||
        rd(shown, s, sizeof s) || ca_u64(s, 0) != vm->cls[CA_C_BM_AMT]) return 0;
    int32_t max = ca_i32(c, 0x11C), amount = ca_i32(c, 0x1CC), step = ca_i32(c, CA_BM_STEP);
    if (max < CA_BM_UNIT || max > CA_MAX_AMT || amount < 0 || amount > max || ca_i32(s, 0x08) != amount ||
        step < 0 || step > 10000) return 0;
    *o = (struct ca_pick){ .obj = obj, .kind = CA_BUCKME, .amount = amount, .min = CA_BM_UNIT, .max = max,
                           .shown = shown, .step = step };
    return 1;
}

static int ca_same_picker(const struct ca_pick *a, const struct ca_pick *b) {
    return a->obj == b->obj && a->kind == b->kind && a->mode == b->mode && a->shown == b->shown;
}

/* ---- input */
#define CA_RIGHT 0x20u
#define CA_LEFT 0x80u
#define CA_L2 0x100u
#define CA_R2 0x200u
#define CA_L1 0x400u
#define CA_R1 0x800u
#define CA_TRIANGLE 0x1000u
#define CA_MASK (CA_LEFT | CA_RIGHT | CA_L1 | CA_R1 | CA_L2 | CA_R2)
#define CA_MASK_ALL 0x7FFFFFFFu           /* while a step is under way */
#define CA_STICK 48                       /* left stick this far up or down: it moves the focus */
#define CA_HOLD_MS 320
#define CA_REPEAT_MS 75
#define CA_TRIG_ON 100
#define CA_TRIG_OFF 60

struct ca_buttons {
    int left_trigger, right_trigger, held;
    int64_t next_ms;
};

/* something besides the step keys is in use: no step starts */
static int ca_others(uint32_t buttons, uint8_t stick_y) {
    return (buttons & ~CA_MASK) || stick_y < 128 - CA_STICK || stick_y > 128 + CA_STICK;
}

/* One direction and one size at a time. Wait for the game to finish each
   step before accepting the next one. A release during the wait still
   resets the hold timer. Returns +-1, +-2 or +-3 (which of the steps), 0 = none. */
static int ca_input(struct ca_buttons *keys, uint32_t buttons, uint8_t l2, uint8_t r2,
                    int64_t now, int waiting) {
    keys->left_trigger = l2 >= (keys->left_trigger ? CA_TRIG_OFF : CA_TRIG_ON);
    keys->right_trigger = r2 >= (keys->right_trigger ? CA_TRIG_OFF : CA_TRIG_ON);
    uint32_t b = buttons & (CA_LEFT | CA_RIGHT | CA_L1 | CA_R1);
    if (keys->left_trigger) b |= CA_L2;
    if (keys->right_trigger) b |= CA_R2;
    int step;
    switch (b) {
        case CA_LEFT:  step = -1; break;
        case CA_RIGHT: step = 1; break;
        case CA_L1:    step = -2; break;
        case CA_R1:    step = 2; break;
        case CA_L2:    step = -3; break;
        case CA_R2:    step = 3; break;
        default: keys->held = 0; return 0;
    }
    if (waiting) return 0;
    if (step != keys->held) {
        keys->held = step;
        keys->next_ms = now + CA_HOLD_MS;
    } else {
        if (now < keys->next_ms) return 0;
        if (now - keys->next_ms >= CA_REPEAT_MS) keys->next_ms = now;
        keys->next_ms += CA_REPEAT_MS;
    }
    return step;
}

/* The amount typed on the keypad, UTF-16: digits only, at most CA_DIGITS; -1 = anything else, nothing too. */
#define CA_DIGITS 9
static int32_t ca_typed(const uint16_t text[CA_DIGITS + 1]) {
    int32_t v = 0;
    int n = 0;
    for (; n < CA_DIGITS && text[n] >= '0' && text[n] <= '9'; n++) v = v * 10 + (text[n] - '0');
    return n && !text[n] ? v : -1;
}
/* The screen is at its end: nothing more until the key is let go. */
static void ca_input_end(struct ca_buttons *keys) { keys->next_ms = INT64_MAX; }

/* ---- steps. The payload never writes an amount: it presses D-pad Left / Right and sets how big the game's own step
   is, and every amount on the way is one the game made, bounded and put on screen. One press that gets there is
   enough for a key's step. */

/* the ATM's next press toward goal: an index into CA_SIZES. Never past the goal, except at a limit, where the game stops */
static int ca_size(const struct ca_pick *p, int32_t goal) {
    int32_t left = goal > p->amount ? goal - p->amount : p->amount - goal;
    int i = CA_NSIZES - 1;
    if (goal == p->min || goal == p->max) {
        for (int k = 2; k < i; k++) if (CA_SIZES[k] >= left) return k;
        return i;
    }
    while (i > 2 && CA_SIZES[i] > left) i--;
    return i;
}
/* what a press did: 0 nothing, 1 the step, 2 only $1 (the size did not get there in time), -1 something else */
static int ca_made(const struct ca_pick *p, int32_t from, int dir, int32_t size) {
    int64_t moved = ((int64_t)p->amount - from) * dir;
    if (moved <= 0) return moved ? -1 : 0;
    if (p->kind == CA_BUCKME) return moved <= size + CA_BM_UNIT / 2 ? 1 : -1;   /* it rounds to whole hundreds first */
    if (moved == size || (moved < size && p->amount == (dir > 0 ? p->max : p->min))) return 1;
    return moved == 1 ? 2 : -1;
}

#endif
