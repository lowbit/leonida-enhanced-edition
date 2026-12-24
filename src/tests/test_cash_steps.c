/* needs: HAS_CASH */
/* The cash steps from pad to amount: the real hooks (the bytes in game/<version>/, run here), the payload's step code and
   a model of the game's script code (UI module: ATM 0x1EA297, 0x88B4E, Confirm 0x1EAA90; BuckMe 0xD5071, 0x202B28),
   frame by frame. The rule under test: what Confirm would pay is always what the screen shows. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#pragma GCC diagnostic ignored "-Wunused-function"
#include "patches.h"

/* ---- what vipatch.c gives cash.h */
enum { S_ORIG, S_DONE, S_MIXED, S_FAIL };
#define IMAGE 0xE840000u
static uint8_t *image, heap[0x4000] __attribute__((aligned(0x4000)));
static uint64_t g_base;
static pid_t g_pid = 1;
static int g_own_gone, notes, verbose;
static char note[256];
static int64_t now;
static int64_t now_ms(void) { return now; }
static void lg(const char *f, ...) { va_list a; if (!verbose) return; va_start(a, f); fprintf(stderr, "%6lld ", (long long)now); vfprintf(stderr, f, a); fputc('\n', stderr); va_end(a); }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(note, sizeof note, f, a); va_end(a); notes++; }
static int phys_rw(uint64_t a, void *v, size_t n, int write) {
    if (!(a >= g_base && a + n <= g_base + IMAGE) && !(a >= (uint64_t)heap && a + n <= (uint64_t)heap + sizeof heap)) return -1;
    memcpy(write ? (void *)a : v, write ? v : (void *)a, n);
    return 0;
}
static int closed;                        /* the game is gone as soon as somebody asks */
static int own_gone(pid_t pid) { (void)pid; return g_own_gone |= closed; }
static int own_site_write(pid_t pid, uint64_t a, const void *b, size_t n) { (void)pid; return phys_rw(a, (void *)b, n, 1); }
static void hex(const char *h, uint8_t *b, int n) { for (int i = 0; i < n; i++) { unsigned v; sscanf(h + 2 * i, "%2x", &v); b[i] = (uint8_t)v; } }
static int lines_state(const struct pline *l, int n) {
    int done = 0, orig = 0; uint8_t b[2048];
    for (int i = 0; i < n; i++) {
        hex(l[i].new_, b, l[i].n); done += !memcmp(b, image + l[i].rva, l[i].n);
        hex(l[i].orig, b, l[i].n); orig += !memcmp(b, image + l[i].rva, l[i].n);
    }
    return done == n ? S_DONE : orig == n ? S_ORIG : S_MIXED;
}
static int lines_write(const struct pline *l, int n, int on) { for (int i = 0; i < n; i++) hex(on ? l[i].new_ : l[i].orig, image + l[i].rva, l[i].n); return 0; }
static int live_state(const struct pline *l, int n) { int s = lines_state(l, n); return s == S_DONE ? 1 : s == S_ORIG ? 0 : -1; }
static int live_write(const struct pline *l, int n, int on) { return lines_write(l, n, on); }
static int32_t pad_read(int32_t handle, uint8_t *data);
static int kernel_dynlib_handle(pid_t pid, const char *name, uint32_t *h) { (void)pid; (void)name; *h = 1; return 0; }
static intptr_t kernel_dynlib_dlsym(pid_t pid, uint32_t h, const char *name) { (void)pid; (void)h; (void)name; return (intptr_t)pad_read; }
#include "cash.h"

/* ---- the player */
enum { DOWN = 0x40, UP = 0x10, CIRCLE = 0x2000, CROSS = 0x4000 };
static struct { uint32_t buttons; uint8_t y, l2, r2; } hand;
static int system_has_pad;
static int32_t pad_read(int32_t handle, uint8_t *d) {
    assert(handle == 7);
    memset(d, 0, 0x20);
    d[4] = d[6] = d[7] = 0x80; d[5] = 0x80;
    if (system_has_pad) { d[3] = 0x80; return 0; }
    memcpy(d, &hand.buttons, 4);
    d[5] = hand.y; d[8] = hand.l2; d[9] = hand.r2;
    return 0;
}
static void let_go(void) { hand.buttons = 0; hand.y = 0x80; hand.l2 = hand.r2 = 0; }
static void press(uint32_t b) { let_go(); hand.buttons = b; if (b & CA_L2) hand.l2 = 255; if (b & CA_R2) hand.r2 = 255; }

/* ---- the game */
enum { OBJ = 0x100, SHOWN = 0x200, ATM_CLASS = 0x1000, STEP_CLASS = 0x1100 };
static int32_t *at(size_t o) { return (int32_t *)(heap + o); }
static int32_t screen, paid;              /* what the ATM shows, what Confirm paid (0 = nothing) */
static uint32_t seen, handled;            /* the buttons of the game's last pad read, and of its last frame */
static uint8_t stick;
static int presses[32];                   /* new presses the game saw, per button bit */
static int64_t deaf_until;                /* the ATM ignores input after a system dialog */
static int focus(void) { return heap[OBJ + 0x81]; }
static int32_t to_pay(void) { return *at(SHOWN + (*at(OBJ + 0x64) == 4 ? 0x30 : 0x38)); }
static void set_amount(int32_t v) {       /* 0x88B4E: controller, widget, arrows, and tell the screen */
    *at(OBJ + 0x68) = v; *at(SHOWN + (*at(OBJ + 0x64) == 4 ? 0x30 : 0x38)) = v;
    int32_t max = *at(OBJ + 0x64) == 4 ? ca_min(*at(OBJ + 0x54), *at(OBJ + 0x58)) : ca_min(*at(OBJ + 0x50), *at(OBJ + 0x5C));
    heap[SHOWN + 0x21] = v > ca_min(10, max); heap[SHOWN + 0x22] = v < max;
    screen = v;
}
static void atm_step(uint32_t b) {        /* 0x1EA297 */
    static const int32_t sizes[] = { 1, 1, 1, 10, 100, 1000, 10000 };
    int32_t t = (int32_t)now + 100000, dir = !(b & CA_LEFT) == !(b & CA_RIGHT) ? 0 : b & CA_LEFT ? -1 : 1, step = 1;
    if (!focus()) return;
    if (*at(OBJ + 0x78) != dir) {
        *at(OBJ + 0x6C) = dir ? t : 0; *at(OBJ + 0x78) = dir; *at(OBJ + 0x7C) = 200; *at(OBJ + 0x74) = 0;
    }
    if (!dir) return;
    int32_t held = t - *at(OBJ + 0x6C), max = *at(OBJ + 0x64) == 4 ? ca_min(*at(OBJ + 0x54), *at(OBJ + 0x58)) : ca_min(*at(OBJ + 0x50), *at(OBJ + 0x5C));
    if (held >= 500) {
        *at(OBJ + 0x7C) -= (*at(OBJ + 0x7C) - 15) / 60;
        step = sizes[held / 1000 > 6 ? 6 : held / 1000];
    }
    if (t - *at(OBJ + 0x74) <= *at(OBJ + 0x7C) && *at(OBJ + 0x74)) return;
    *at(OBJ + 0x74) = t;
    int32_t v = *at(OBJ + 0x68) + step * dir, min = ca_min(10, max);
    set_amount(v < min ? min : v > max ? max : v);
}
static void frame_pad(void) {
    uint8_t d[0x20];
    int32_t (*read)(int32_t, uint8_t *);
    memcpy(&read, image + CA_GOT, 8);
    assert(read(7, d) == 0);
    uint32_t b;
    memcpy(&b, d, 4);
    if (d[3] & 0x80) b = 0;
    for (int i = 0; i < 31; i++) presses[i] += (b & ~seen) >> i & 1;
    seen = b; stick = d[5];
}
/* ---- BuckMe: a new press of a key grows the step, then moves the amount by it */
enum { PHONE = 0x400, VIEW = 0x700, SHOWN_BM = 0x800, BM_CLASS = 0x1200, BM_AMT_CLASS = 0x1300 };
static int64_t bm_timer;
static int32_t bm_limit;                  /* one the payload cannot see (a balance limit of the story) */
static void phone_step(uint32_t b) {
    if (bm_timer && now >= bm_timer) { *at(PHONE + 0x1C8) = 0; bm_timer = 0; }
    uint32_t fresh = b & ~handled & (CA_LEFT | CA_RIGHT);
    if (!fresh) return;
    int32_t grown = *at(PHONE + 0x1C8) + 100, size = grown > 10000 ? 10000 : grown, v = *at(PHONE + 0x1CC);
    int32_t near = v % 100 < 50 ? v - v % 100 : v + 100 - v % 100;
    *at(PHONE + 0x1C8) = size; bm_timer = now + 300;
    if (fresh == CA_RIGHT) v = v >= bm_limit - size ? bm_limit : near + size;
    else v = v < size ? 100 : near - size;
    v = v > bm_limit ? bm_limit : v < 100 ? 100 : v;
    *at(PHONE + 0x1CC) = *at(SHOWN_BM + 8) = screen = v;
}
static int phone;
static void frame_script(void) {
    *(int32_t *)(image + CA_CLOCK) = (int32_t)now + 100000;
    if (phone) { phone_step(seen); assert(*at(PHONE + 0x1CC) == screen); handled = seen; return; }
    if (now >= deaf_until) {              /* events come before the frame's step code */
        if ((seen & DOWN) || stick > 200) heap[OBJ + 0x81] = 0;
        if ((seen & UP) || stick < 50) heap[OBJ + 0x81] = 1;
        if ((seen & ~handled & CROSS) && !focus()) paid = to_pay();
        atm_step(seen);
    }
    handled = seen;
    /* the rule: whatever the player does next, Confirm pays what the screen shows */
    if (!focus() && to_pay() != screen) {
        fprintf(stderr, "Confirm would pay $%d, the screen shows $%d\n", to_pay(), screen);
        assert(to_pay() == screen);
    }
}

/* ---- the game's keyboard (0x6E70140 opens it, 0x244D250 runs every frame) and the system dialog behind it */
static struct { int up, ends, vanished; int64_t since; char title[64]; } dialog;
static uint32_t *kb_state(void) { return (uint32_t *)(image + CA_KB_STATE); }
static void kb_open(const uint8_t *p) {
    uint64_t title;
    uint32_t n[2];
    if (*kb_state() == 0 || image[CA_KP_KB_OPEN]) return;
    memcpy(&title, p + 8, 8); memcpy(n, p + 0x20, 8);
    assert(p[0] == 3 && n[0] == 9 && n[1] > 3);
    for (int i = 0; i < 64; i++) dialog.title[i] = (char)((uint16_t *)title)[i];
    *(uint16_t *)(image + CA_KB_TEXT) = 0;
    *kb_state() = 0; image[CA_KP_KB_OPEN] = 1;
    dialog.up = 1; dialog.ends = dialog.vanished = 0; dialog.since = now;
}
static void kb_update(void) {
    if (*kb_state() == 0 && image[CA_KP_KB_OPEN] && dialog.ends) { *kb_state() = (uint32_t)dialog.ends; image[CA_KP_KB_OPEN] = 0; }
    image[CA_KP_KB_OPEN + 1] = image[CA_SYS_PAD];
}
static void main_loop(void) {             /* the call at 0xD17775, ours or the game's */
    int32_t rel;
    void (*call)(void);
    memcpy(&rel, image + gCAK[1].rva + 1, 4);
    uint8_t *to = image + gCAK[1].rva + 5 + rel;
    memcpy(&call, &to, 8);
    call();
}
static void stub(uint32_t rva, uint64_t fn) { uint8_t *p = image + rva; p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &fn, 8); p[10] = 0xFF; p[11] = 0xE0; }

/* ---- one ms at a time; the frame's pad read and its script code are apart, so the payload runs in between */
static int frame_ms = 16, nap_ms = 4, alive = 1;
static int64_t stall_at, stall_end;       /* the game does not run in between; its clock does */
static void run(int ms) {
    for (; ms > 0; ms--) {
        now++;
        if (dialog.up && now - dialog.since > 100) system_has_pad = 1;
        image[CA_SYS_PAD] = (uint8_t)system_has_pad;
        if (now < stall_at || now >= stall_end) {
            if (now % frame_ms == 0) frame_pad();
            if (now % frame_ms == 1) main_loop();
            if (now % frame_ms == frame_ms * 2 / 5) frame_script();
        }
        if (alive && now % nap_ms == 0) ca_fast();
        if (alive && now % 50 == 0) ca_tick();
    }
}
static void put64(uint64_t a, uint64_t v) { assert(!phys_rw(a, &v, 8, 1)); }
static void find(uint32_t obj) {          /* the payload with its classes found and this object noted, as after a game start */
    put64(g_base + CA_HEAP_PTR, (uint64_t)heap); put64(g_base + CA_HEAP_SZ, sizeof heap);
    int r = ca_on();
    assert(r == 0 || r == 1);
    g_ca.vm = (struct ca_vm){ .heap = (uint64_t)heap, .size = sizeof heap };
    for (int i = 0; i < CA_NCLS; i++) {
        g_ca.vm.cls[i] = (uint64_t)heap + ATM_CLASS + 0x100u * (uint32_t)i;
        put64(g_ca.vm.cls[i] + 0x10, CA_CLS[i].h1); put64(g_ca.vm.cls[i] + 0x18, CA_CLS[i].h2);
    }
    assert(!ca_note((uint64_t)heap + obj));
    run(200);
    assert(g_ca.drive);
}
static void clean(void) {
    memset(heap, 0, sizeof heap); memset(presses, 0, sizeof presses);
    let_go(); seen = handled = 0; stick = 0x80; paid = 0; deaf_until = 0; system_has_pad = 0; alive = 1; phone = 0;
    memset(&dialog, 0, sizeof dialog); *kb_state() = UINT32_MAX; image[CA_KP_KB_OPEN] = 0; notes = 0;
    memset(image + 0xE81C300, 0, 0x10); g_ca.hint_shown = 3;
}
static int32_t there = 44144, room = 20000;   /* the money that can be moved, and the room for it on the other side */
static void open_atm(int mode, int32_t amount) {   /* withdraw: from the bank to the wallet; deposit: the other way round */
    clean();
    put64((uint64_t)heap + OBJ, (uint64_t)heap + ATM_CLASS); put64((uint64_t)heap + SHOWN, (uint64_t)heap + STEP_CLASS);
    put64((uint64_t)heap + OBJ + 0x48, (uint64_t)heap + SHOWN);
    *at(OBJ + 0x64) = mode; heap[OBJ + 0x80] = heap[OBJ + 0x81] = heap[SHOWN + 0x20] = 1;
    *at(OBJ + (mode == 4 ? 0x54 : 0x5C)) = room; *at(OBJ + (mode == 4 ? 0x58 : 0x50)) = there;
    set_amount(amount);
    find(OBJ);
}
static void open_phone(int32_t amount, int32_t limit) {
    clean();
    phone = 1; bm_timer = 0; bm_limit = limit;
    put64((uint64_t)heap + PHONE, (uint64_t)heap + BM_CLASS); put64((uint64_t)heap + SHOWN_BM, (uint64_t)heap + BM_AMT_CLASS);
    put64((uint64_t)heap + PHONE + 0x88, (uint64_t)heap + VIEW); put64((uint64_t)heap + VIEW + 0xA0, (uint64_t)heap + SHOWN_BM);
    heap[PHONE + 8] = 1; *at(PHONE + 0xE0) = 1; *at(PHONE + 0x11C) = 25640; *at(PHONE + 0x1FC) = 0x100; *at(PHONE + 0x230) = 0x10;
    *at(PHONE + 0x1CC) = *at(SHOWN_BM + 8) = screen = amount;
    find(PHONE);
}
static void tap(uint32_t b, int32_t want) {
    press(b); run(60); let_go(); run(300);
    if (screen != want) fprintf(stderr, "$%d on screen, $%d wanted\n", screen, want);
    assert(screen == want && to_pay() == want && g_ca.drive);
}

/* Review 1, B1: R2 (or another step key) held at $5,000 and the focus moved down to Confirm in the middle of a step */
static void test_leave_the_box(void) {
    static const uint32_t keys[] = { CA_R2, CA_L2, CA_R1, CA_L1, CA_RIGHT };
    for (int stick = 0; stick < 2; stick++) for (int k = 0; k < 5; k++) for (int after = 1; after < 200; after++) {
        open_atm(4, 5000);
        press(keys[k]); run(after);
        if (stick) hand.y = 255; else hand.buttons |= DOWN;
        run(150); let_go(); run(100);
        press(CROSS); run(50); let_go(); run(50);
        assert(!paid || paid == screen);
        run(500);
        assert(to_pay() == screen);
    }
}
static void test_taps(void) {
    for (int mode = 2; mode <= 4; mode += 2) {
        open_atm(mode, 5000);
        tap(CA_RIGHT, 5001); tap(CA_R1, 5101); tap(CA_R2, 6101); tap(CA_L2, 5101); tap(CA_L1, 5001); tap(CA_LEFT, 5000);
        for (int i = 1; i <= 14; i++) tap(CA_R2, 5000 + 1000 * i);
        tap(CA_R1, 19100); tap(CA_R2, 20000); tap(CA_R2, 20000); tap(CA_RIGHT, 20000);
        for (int i = 1; i <= 19; i++) tap(CA_L2, 20000 - 1000 * i);
        tap(CA_L2, 10); tap(CA_L1, 10); tap(CA_R1, 110);
    }
}
static void test_hold(void) {
    open_atm(4, 5000);
    press(CA_R1); run(1000);
    int32_t at_1s = screen;
    assert(at_1s >= 5600 && at_1s <= 6200 && (at_1s - 5000) % 100 == 0);
    let_go(); run(300);
    int32_t end = screen;
    assert(end - at_1s <= 100);
    press(CA_R2); run(5000); let_go(); run(200);
    assert(screen == 20000 && to_pay() == 20000 && g_ca.drive);
}
/* Review 1, S3: a button pressed during steps is not a new press for the game each time a step ends */
static void test_held_buttons(void) {
    for (int after = 1; after < 120; after += 3) {
        open_atm(4, 5000);
        press(CA_R2); run(after);
        int before = presses[14];
        hand.buttons |= CROSS; run(1500);
        assert(presses[14] - before <= 1);
        assert(presses[9] == 0 && presses[11] == 0);   /* the step keys never */
        let_go(); run(100); press(CROSS); run(50);
        assert(presses[14] - before >= 1);             /* let go and pressed again: the game's */
    }
    open_atm(4, 5000);                    /* the screen closes with R2 still down: not a shot afterwards */
    press(CA_R2); run(500); heap[OBJ + 0x80] = 0; run(400);
    assert(!g_ca.drive && presses[9] == 0 && !(seen & CA_R2));
    let_go(); run(50); press(CA_R2); run(50);
    assert(presses[9] == 1);
}
/* Cross in the moment a step of $1,000 begins: no step. Later in it: the step is made, and the game does not see Cross before its end */
static void test_other_button(void) {
    open_atm(4, 5000); press(CA_R2);
    for (int i = 0; g_ca.op.phase != OP_HIDE; run(1)) assert(i++ < 100);
    hand.buttons |= CROSS; run(300);
    assert(screen == 5000 && to_pay() == 5000 && !g_ca.op.phase);
    open_atm(4, 5000); press(CA_R2);
    for (int i = 0; g_ca.op.phase != OP_PRESS; run(1)) assert(i++ < 100);
    hand.buttons |= CROSS;
    for (; g_ca.op.phase; run(1)) assert(!presses[14]);
    assert(screen == 6000 && to_pay() == 6000);
}
/* a payload that comes late or dies: the amount is still the game's, never past the goal, and the buttons come back */
static void test_slow_payload(void) {
    static const int naps[] = { 4, 9, 23, 41 };
    for (int f = 8; f <= 33; f += 5) for (int n = 0; n < 4; n++) {
        frame_ms = f; nap_ms = naps[n];
        open_atm(4, 5000);
        press(CA_R2); run(200); let_go(); run(3000);
        assert(screen >= 5000 && screen <= 6000 && to_pay() == screen);
    }
    frame_ms = 16; nap_ms = 4;
    for (int after = 1; after < 60; after++) {
        open_atm(4, 5000);
        press(CA_R2); run(after); alive = 0; run(300 * 16 + 100); let_go(); run(50);
        assert(to_pay() == screen && screen >= 5000 && screen <= 6000);
        press(CROSS); run(50);
        assert(presses[14] == 1);
    }
}
static void tap_phone(uint32_t b, int gap, int32_t want) {
    press(b); run(60); let_go(); run(gap);
    if (screen != want) fprintf(stderr, "BuckMe: $%d on screen, $%d wanted\n", screen, want);
    assert(screen == want && g_ca.drive);
}
static void test_buckme_steps(void) {
    for (int gap = 60; gap < 800; gap += 7) {   /* around the 300 ms after which the game forgets its step */
        open_phone(1000, 25640);
        tap_phone(CA_RIGHT, gap, 1100); tap_phone(CA_R1, gap, 2100); tap_phone(CA_R2, gap, 12100);
        tap_phone(CA_L1, gap, 11100); tap_phone(CA_LEFT, gap, 11000); tap_phone(CA_L2, gap, 1000);
    }
    open_phone(1000, 7340);               /* at a limit only the game knows: nothing more until the key is let go */
    press(CA_R1); run(4000);
    assert(screen == 7340 && g_ca.drive && g_ca.fails == 0 && !g_ca.op.phase);
    let_go(); run(700); tap_phone(CA_L1, 400, 6300);
    run(400);
    assert(*at(PHONE + 0x1C8) == 0);
}

/* Triangle, type, end the dialog with a button that stays down for a while */
static void ask(void) {
    let_go(); run(100); press(CA_TRIANGLE); run(80); let_go(); run(400);
    assert(dialog.up && system_has_pad && g_ca.kp.step);
}
static void answer(int ends, const char *text, uint32_t button, int down_ms) {
    for (size_t i = 0; i <= strlen(text); i++) ((uint16_t *)(image + CA_KB_TEXT))[i] = (uint8_t)text[i];
    dialog.up = 0; dialog.ends = ends; system_has_pad = 0;
    press(button); run(down_ms); let_go();
}
static int same(const char *a, const char *b) { return !strcmp(a, b); }
static void test_keypad(void) {
    static const int deaf[] = { 0, 300, 900, 1500 };
    static const struct { const char *text; int32_t v; } typed[] = { { "1234", 1234 }, { "20000", 20000 }, { "19999", 19999 }, { "10", 10 }, { "100", 100 }, { "101", 101 }, { "99", 99 } };
    for (int d = 0; d < 4; d++) for (int i = 0; i < 7; i++) for (int down = 20; down <= 420; down += 200) {
        open_atm(4, 100); ask();
        assert(same(dialog.title, "Withdraw: $10 to $20000"));
        deaf_until = now + deaf[d];
        answer(1, typed[i].text, CROSS, down); run(6000);
        if (screen != typed[i].v) fprintf(stderr, "%s typed, $%d on screen\n", typed[i].text, screen);
        assert(screen == typed[i].v && to_pay() == screen && focus() && notes == 0);
        assert(presses[14] == 0 && presses[12] == 0 && !paid);   /* neither the dialog's Cross nor Triangle reached the ATM */
        tap(CA_LEFT, screen > 10 ? screen - 1 : 10);
        press(CROSS); run(50);
        assert(presses[14] == 1);
    }
    /* Review 1, B1 case 2: the focus moved away while the ATM does not listen yet, or in the middle of the steps */
    for (int stick = 0; stick < 2; stick++) for (int after = 200; after < 2600; after += 17) {
        open_atm(4, 100); ask();
        deaf_until = now + 900;
        answer(1, "20000", CROSS, 20); run(after);
        if (stick) hand.y = 255; else press(DOWN);
        run(100); let_go(); run(100); press(CROSS); run(50); let_go(); run(4000);
        assert(!paid || paid == to_pay());
        assert(to_pay() == screen && (screen == 20000 || notes));
    }
    /* a stall after the dialog: a hold that got older meanwhile must not make a larger step */
    for (int len = 100; len <= 1500; len += 200) for (int at = 100; at < 1500; at += 7) {
        open_atm(4, 100); ask();
        deaf_until = now + 600;
        answer(1, "1234", CROSS, 20);
        stall_at = now + at; stall_end = stall_at + len;
        run(at + len + 6000);
        if (screen > 1234) fprintf(stderr, "1234 typed, $%d on screen (stall of %d ms after %d ms)\n", screen, len, at);
        assert(screen <= 1234 && to_pay() == screen && (screen == 1234 || notes));
    }
    for (int len = 100; len <= 1500; len += 200) for (int at = 0; at < 120; at++) {   /* and a held key makes only its own steps */
        open_atm(4, 5000);
        stall_at = now + at; stall_end = stall_at + len;
        press(CA_R1); run(at + len + 60); let_go(); run(3000);
        assert(to_pay() == screen && (screen - 5000) % 100 == 0);
    }
    stall_at = stall_end = 0;
    static const struct { int ends; const char *text; int says; } nothing[] = {
        { 2, "500", 0 }, { 1, "", 0 }, { 1, "5", 1 }, { 1, "20001", 1 }, { 1, "999999999", 1 }, { 1, "12.5", 1 }, { 3, "500", 0 },
    };
    for (int i = 0; i < 7; i++) {
        open_atm(4, 100); ask(); answer(nothing[i].ends, nothing[i].text, CIRCLE, 60); run(1500);
        assert(screen == 100 && to_pay() == 100 && notes == nothing[i].says && g_ca.drive && !g_ca.kp.step);
        tap(CA_R1, 200);
    }
    open_atm(4, 100); ask();              /* the ATM never listens: the player is told, the buttons come back */
    deaf_until = now + 60000;
    answer(1, "1234", CROSS, 20); run(6000);
    assert(screen == 100 && to_pay() == 100 && notes == 1 && same(note, "$1234 was not entered. The amount is $100."));
    deaf_until = 0; press(CIRCLE); run(50);
    assert(presses[13] == 1);
    open_atm(4, 100); ask();              /* the ATM closed under the dialog */
    heap[OBJ + 0x80] = 0;
    answer(1, "1234", CROSS, 20); run(1500);
    assert(to_pay() == 100 && !g_ca.drive && notes == 1);
}
/* The limit is the smaller of the money and the room for it; an amount typed above it changes nothing */
static void test_limits(void) {
    for (int mode = 2; mode <= 4; mode += 2) for (int less = 0; less < 2; less++) {
        there = less ? 7350 : 44144; room = less ? 20000 : 7350;
        open_atm(mode, 100);
        press(CA_R2); run(3000); let_go(); run(300);
        assert(screen == 7350 && to_pay() == 7350 && g_ca.drive && !g_ca.fails);
        tap(CA_L1, 7250);
        ask(); answer(1, "7351", CROSS, 20); run(1000);
        assert(screen == 7250 && to_pay() == 7250 && same(note, "$7351 is not between $10 and $7350. The amount stays at $7250."));
    }
    there = 44144; room = 20000;
}
/* Review 1, S1: the input always comes back */
static void test_input_comes_back(void) {
    open_atm(4, 100); ask();              /* the dialog goes away without a result */
    dialog.up = 0; system_has_pad = 0;
    for (int i = 0; i < 10; i++) { press(CIRCLE); run(100); let_go(); run(100); }
    press(CIRCLE); run(200);
    assert(presses[13] >= 1 && screen == 100);
    open_atm(4, 100); ask();              /* a trigger that never quite comes up */
    answer(1, "1234", CROSS, 20); hand.l2 = 70; run(10500);
    int before = presses[13];
    hand.buttons = CIRCLE; run(100);
    assert(presses[13] == before + 1 && notes >= 1 && to_pay() == screen);
}

/* HQ Cash Control in the same game: found in its own block behind the GOT slot (1.1.3 to 1.1.7), and at its fixed place in
   the one version it is made for (1.1.2 and 1.1.8), also when it comes while a picker is open. Ours stays out then. */
static void test_hq(void) {
    const uint32_t magic = 0x48534143u;
    uint64_t was = 0;
    clean(); lines_write(gCAL, 2, 0);
    assert(!phys_rw(g_base + CA_GOT, &was, 8, 0));
    put64((uint64_t)heap + 0x3000, magic); put64(g_base + CA_GOT, (uint64_t)heap + 0x3100);
    assert(ca_hq_running() && ca_on() == 2 && g_ca.hq && !g_ca.on && lines_state(gCAL, 2) == S_ORIG);
    put64((uint64_t)heap + 0x3000, magic + 1); assert(!ca_hq_running());
    put64(g_base + CA_GOT, was); assert(!ca_hq_running());
#ifdef CA_HQ_STATE
    *(uint32_t *)(image + CA_HQ_STATE) = magic;
    assert(ca_hq_running() && ca_on() == 2 && g_ca.hq && !g_ca.on && lines_state(gCAL, 2) == S_ORIG);
    for (int after = 1; after < 200; after += 7) {
        *(uint32_t *)(image + CA_HQ_STATE) = 0;
        open_atm(4, 5000);
        press(CA_R2); run(after); *(uint32_t *)(image + CA_HQ_STATE) = magic; run(2100);
        assert(g_ca.hq && !g_ca.drive && !g_ca.op.phase && to_pay() == screen);
        let_go(); run(50);
        int32_t left = screen;
        press(CA_R1); run(50); let_go(); run(50); press(CROSS); run(50);
        assert(screen == left && presses[11] == 1 && presses[14] == 1);   /* the keys are the game's, and HQ's, again */
    }
    for (int typed = 0; typed < 2; typed++) {   /* it came while the picker was open: the next key or typed amount makes no step, and HQ has it at once */
        *(uint32_t *)(image + CA_HQ_STATE) = 0;
        open_atm(4, 5000); if (typed) ask();
        g_ca.health_at = now + 2000;
        *(uint32_t *)(image + CA_HQ_STATE) = magic;
        if (typed) answer(1, "1234", CROSS, 20); else press(CA_R2);
        for (int i = 0; i < 600 && !g_ca.hq; i++) { run(1); assert(!g_ca.op.phase); }
        assert(g_ca.hq && !g_ca.drive && screen == 5000 && to_pay() == 5000 && notes == typed);
    }
    *(uint32_t *)(image + CA_HQ_STATE) = 0;
#endif
    open_atm(4, 5000);                    /* seen when a step is about to begin: there is none */
    put64((uint64_t)heap + 0x3000, magic); put64(g_base + CA_GOT, (uint64_t)heap + 0x3100);
    ca_op_start(&g_ca.pk, 1000, &(struct ca_st){0}, now);
    assert(!g_ca.op.phase && !g_ca.health_at);
    put64(g_base + CA_GOT, was); assert(!ca_hq_running());
    ca_op_start(&g_ca.pk, 1000, &(struct ca_st){0}, now); assert(g_ca.op.phase == OP_HIDE);
}

/* the game closes right after the pad hook went in: nothing more is written to it */
static void test_closed(void) {
    uint8_t was[sizeof(struct ca_al)];
    clean(); lines_write(gCAL, 2, 0); memset(image + CA_AL_ST, 0x5A, sizeof was); memcpy(was, image + CA_AL_ST, sizeof was);
    closed = 1;
    assert(ca_on() == -1 && !g_ca.on && lines_state(gCAL, 2) == S_ORIG);
    assert(!memcmp(was, image + CA_AL_ST, sizeof was));
    closed = g_own_gone = 0;
}

int main(int argc, char **argv) {
    (void)argv;
    verbose = argc > 1;
    image = mmap(NULL, IMAGE, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    assert(image != MAP_FAILED);
    g_base = (uint64_t)image;
    lines_write(gCA, 1, 0); lines_write(gCAL, sizeof gCAL / sizeof gCAL[0], 0);
    lines_write(gCAK, 2, 0);
    stub(CA_KP_UPDATE, (uint64_t)kb_update); stub(CA_KP_OPEN, (uint64_t)kb_open);
    put64(g_base + CA_GOT, (uint64_t)pad_read);
    test_leave_the_box();
    test_taps();
    test_hold();
    test_held_buttons();
    test_other_button();
    test_slow_payload();
    test_buckme_steps();
    lines_write(gCAK, 2, 1);              /* the Cash Keypad row on */
    test_leave_the_box();
    test_keypad();
    test_limits();
    test_input_comes_back();
    test_closed();
    test_hq();
    puts("Cash steps from pad to amount passed");
    return 0;
}
