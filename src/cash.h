/* Cash steps (option "ATM cash steps", off by default; payload only, own memory block). Included by vipatch.c.

   The amount moves in fixed linear steps instead of the game's accelerating D-pad: at an ATM (withdraw or deposit)
   D-pad Left / Right $1, L1 / R1 $100, L2 / R2 $1,000, in BuckMe $100, $1,000 and $10,000. A tap is one step; a held
   button steps once, waits 320 ms, then steps every 75 ms. The first picker of each kind shows a notification naming
   the keys. Only the picker's amount is chosen this way: the game still does the transaction with its own limits, and
   no balance is ever written.

   Built on the findings of Amirreza-HQ's hq-cash-control (MIT, third_party/hq-cash-control/LICENSE): the pad read hook
   (asm/cash_pad.asm) and the script VM classes of the pickers. The step rule is our own: the payload presses D-pad Left /
   Right and sets how large the game's step is (the ATM counts in tens, hundreds and thousands when a key is held for
   seconds, BuckMe adds $100 per press in a row); the game makes the step, bounds it and shows it.

   How it runs (game_loop): ca_tick every 50 ms finds the classes (once per game, again after a save load moved them),
   and asm/cash_alloc.asm notes every cash screen the game makes from then on, so the script heap is only searched
   when there is something to find: once after the classes were found, and when a new screen's object was moved by the
   game's memory clean-up. While a picker is open ca_fast runs every 4 ms and the pad hook hides the step buttons and
   the left stick's X from the game.

   Cash keypad (option of its own, works while the steps are on): Triangle at an ATM opens the game's own number pad
   (asm/cash_keypad.asm). The game then steps to the typed amount, by thousands, hundreds, tens and ones. No button
   reaches the game from Triangle until the pad is closed, everything is let go and the amount is there.

   What guards the money: the payload never writes an amount, so what Confirm pays is always an amount the game made and
   shows. The picker is read in full and refused when anything disagrees (cash_picker.h). No step starts while anything
   besides the step keys is in use; during one every button and both sticks are hidden, and what was pressed meanwhile
   stays hidden until it is let go. A step the game does not make leaves the amount where the game has it. */

#define CA_CAVE    0xE803900u            /* asm/cash_pad.asm, 317 B (gCA) */
#define CA_ST      0xE803A80u            /* hook state, struct ca_st */
#define CA_AL_ST   0xE81C100u            /* asm/cash_alloc.asm state, struct ca_al */
#define CA_KP_ST    0xE81C300u            /* asm/cash_keypad.asm state, struct ca_kp */
/* hq-cash-control (read up to 9c46086, its 1.1.8) is made for 01.002.001 only. Its state begins with the magic "CASH".
   Up to 1.1.2 and again in 1.1.8 that is at a fixed place in the game's bss: CA_HQ_STATE, only in that version's
   data_cash.h. It stays there until the game closes, as its hooks do. From 1.1.3 to 1.1.7 it is in a memory block of
   HQ's own, and scePadReadState's GOT slot points at its pad hook, block +0x100: found through that pointer, one hook
   deep. With another mod's hook in front of it, it is not seen (the README says not to run the two together). */
#define CA_HQ_MAGIC 0x48534143u
#define CA_HQ_HOOK  0x100u                /* its pad hook's offset in its block (CASH_OWN_PAD_OFF) */
#define CA_NURSERY  0x200000u             /* the heap's first 2 MB: new objects, moved out by the next clean-up */
#define CA_MOD_VA   0x080414000000ull     /* where 01.003.001 usually has its UI module: looked at first (01.002.001: found through the heap) */
#include "cash_picker.h"
#define CA_GAP_MS 35                      /* after the game made a step, before the next one */
#define CA_TAKE_MS 500                    /* a press the game does not read in this time is withdrawn */
#define CA_SETTLE_MS 400                  /* a press it read has to show in the amount by then */
#define CA_SETTLE_FRAMES 3                /* and the game has to have run: in a stall the step is still to come */
#define CA_STALL_MS 5000                  /* the longest stall waited for */
#define CA_OTHERS 3                       /* steps of another size on the way to a typed amount, then it is left */
#define CA_NO_REPEAT_MS 60000             /* the ATM does not repeat a step it thinks lies this far ahead */
#define CA_MISS_MS 20                     /* a picker that is not there for this long is closed */
#define CA_BM_REST_LO 200                 /* BuckMe: this long after a press the game may be about to end its step ... */
#define CA_BM_REST_HI 600                 /* ... (300 ms), so the next one waits until it has, or until then */
#define CA_SHORT 3                        /* so many $1 steps instead of larger ones: the size does not work here */
#define CA_KP_ASK_MS 1000                 /* the game's main loop has to open the number pad by then */
#define CA_KP_UP_MS 150                   /* every button up this long before the typed amount goes in */
#define CA_KP_GONE_MS 1000                /* the system let go of the pad this long and no result: the number pad is gone */
#define CA_KP_OLD_MS 10000                /* the longest the game's input waits without a number pad on screen */
#define CA_KP_AGAIN 5                     /* the ATM takes no input for a moment after a system dialog */
#define CA_SLICE_MS 20                    /* one tick's share of a class or heap search */
#define CA_REST_MS 1000                   /* between two heap searches; class searches start with it and double */
#define CA_REST_MAX 8000
#define CA_MOVES_MS 60000                 /* a new object that disappears in this time may have been moved */
/* Game paused: byte 1 of ui_time_flags (gta6re/atlas/input-ui.md 0xAD0E3DC; bit 0x100) is set with the pause menu
   and with the PS button's menu (console 2026-12-18: picker 0x000, pause menu 0x10C, PS menu 0x100). The picker
   takes no input then: its keys go back to the game and no step is made. */
#define CA_PAUSED  (UI_TIME_FLAGS + 1)

struct ca_st {                            /* asm/cash_pad.asm state */
    uint64_t next;                        /* +0x00 what the GOT slot held */
    uint32_t active, mask, raw, seq;      /* +0x08 */
    uint8_t l2, r2, stick, y;             /* +0x18 raw triggers, centre left stick X, raw left stick Y */
    int32_t prim;                         /* +0x1C primary pad handle, 0 = none */
    uint32_t inj, preq, pack, lease;      /* +0x20 pulse button, requests, taken; dead man (reads since our last check) */
    uint64_t calls;                       /* +0x30 */
    uint32_t held, pad0;                  /* +0x38 hidden until let go */
};
_Static_assert(sizeof(struct ca_st) == 64, "ca_st is the cave's 64 B state");
_Static_assert(offsetof(struct ca_st, prim) == 0x1C && offsetof(struct ca_st, inj) == 0x20 &&
               offsetof(struct ca_st, lease) == 0x2C && offsetof(struct ca_st, held) == 0x38, "ca_st offsets as in asm/cash_pad.asm");
struct ca_al { uint64_t cls[4]; uint32_t made, pad[3]; uint64_t at[16]; };
struct ca_kp {                            /* asm/cash_keypad.asm state */
    uint32_t ask, done, res, pad0;        /* +0x00 request, answered, answer */
    uint32_t type, lang; uint64_t title, none, text; uint32_t len, who;   /* +0x10 what the game's keyboard takes */
    uint64_t pad1; uint16_t name[64];     /* +0x40 */
};
_Static_assert(offsetof(struct ca_kp, type) == 0x10 && offsetof(struct ca_kp, title) == 0x18 && offsetof(struct ca_kp, len) == 0x30 &&
               offsetof(struct ca_kp, name) == 0x40, "ca_kp offsets as in asm/cash_keypad.asm");
struct ca_kb {                            /* the game's keyboard */
    uint32_t state;                       /* 0 typing, 1 done, 2 cancelled, 3 failed */
    uint8_t open, overlay;                /* the dialog is up; the system still has the pad */
};
_Static_assert(offsetof(struct ca_al, made) == 0x20 && offsetof(struct ca_al, at) == 0x30, "ca_al offsets as in asm/cash_alloc.asm");

static struct {
    int on;                               /* hooks in this game (the option was on and ca_apply put them in or found them) */
    int hq;                               /* hq-cash-control seen: we stay out */
    struct ca_vm vm;
    /* class search through the heap (ca_resolve): position, pointers already looked at, rest after a whole pass */
    int refused;                          /* classes with another layout, one bit each: not used, not searched for */
    uint64_t res_off; size_t res_in; int res_logged; int64_t res_at, res_t0, res_rest; uint64_t seen[2048];
    /* the cash screens known now, and the heap search for ones that moved (ca_look) */
    struct { uint64_t at; int64_t moves_until; } known[32];
    int nknown, search, pass_logged; uint32_t made; uint64_t sw_off; int64_t pass_at, pass_t0;
    int drive; struct ca_pick pk; int64_t miss_t;   /* since when the picker cannot be read, 0 = it can */
    int fails, skip;                      /* steps the game did not make; 1 = this picker is left to the game */
    /* the step under way: phase, the amount it goes to, its last press (from, way, size in $, how long the key
       seems held) and when, $1 presses instead, frames the game ran since it read the press (by its clock) */
    struct { int phase, taken, heard, dir, shorts, others, typed, again, frames; int32_t start, goal, from, size, held, clock; uint32_t seq; int64_t t; } op;
    /* keypad: ready = its hook is in; step = what we wait for; the amount typed (-1 = none) for the picker it was typed at */
    struct { int ready, step, withdrawn, shown, triangle; uint32_t ask, seq; int32_t typed; int64_t t, up_at; } kp;
    struct ca_buttons keys; int64_t done_ms, pressed_t;   /* the last step's end, the game's last read of a press */
    int steps; int32_t open_amt;
    int64_t health_at;
    int hint_shown;                       /* one bit per kind of screen */
    uint64_t calls_last; int calls_logged; /* hook call count at the last health check */
    uint32_t seq_last; int64_t seq_ms;    /* primary pad reads: when the count last moved */
    int paused, paused_logged;            /* game paused over the open picker: hook inactive until it resumes */
} g_ca;

static void ca_reset(void) { memset(&g_ca, 0, sizeof g_ca); }
static int ca_rd(uint64_t a, void *v, size_t n) { return phys_rw(a, v, n, 0); }
static int ca_wr(uint64_t a, const void *v, size_t n) { return phys_rw(a, (void *)v, n, 1); }
static int ca_wr32(uint64_t a, uint32_t v) { return ca_wr(a, &v, 4); }
static int ca_hq_running(void) {          /* hq-cash-control is in this game (see CA_HQ_MAGIC) */
    uint64_t slot = 0; uint32_t m = 0;
#ifdef CA_HQ_STATE
    if (!ca_rd(g_base + CA_HQ_STATE, &m, 4) && m == CA_HQ_MAGIC) return 1;
#endif
    if (ca_rd(g_base + CA_GOT, &slot, 8) || slot < CA_HQ_HOOK || slot == g_base + CA_CAVE) return 0;
    return !ca_rd(slot - CA_HQ_HOOK, &m, 4) && m == CA_HQ_MAGIC;
}

/* ---- hook: put the cave in, then point the GOT slot at it (game stopped, read back).
   0 = in, 1 = already in (payload restart), 2 = hq-cash-control has the pad hook (we stay out), -1 = failed */
static int ca_apply(void) {
    uint64_t cave = g_base + CA_CAVE, slot = 0, real = 0, chk = 0; uint32_t h = 0;
    if (ca_hq_running()) { g_ca.hq = 1; return 2; }   /* its hook in the GOT slot (also logged by own_tick) */
    if (!kernel_dynlib_handle(g_pid, "libScePad.sprx", &h) && h) {
        intptr_t r = kernel_dynlib_dlsym(g_pid, h, "scePadReadState");
        if (r > 0) real = (uint64_t)r;
    }
    if (!real) lg("ATM cash steps: libScePad's scePadReadState not found: whatever the GOT slot holds is called");
    if (ca_rd(g_base + CA_GOT, &slot, 8) || !slot) { lg("ATM cash steps: GOT slot %x not readable", CA_GOT); return -1; }
    int st = lines_state(gCA, N_LINES(gCA));
    if (slot == cave) {
        if (st != S_DONE) { lg("ATM cash steps: the GOT slot points at our cave but the cave holds other bytes"); return -1; }
        ca_wr32(g_base + CA_ST + 8, 0);   /* an earlier run may have stopped with a picker open */
        return 1;
    }
    if (st == S_DONE && slot != real) {
        /* our cave is in this game already (payload restart) and another mod's hook holds the slot: it may call ours
           next, so ours must not call it (a loop). Ours stays where it is in that chain. */
        ca_wr32(g_base + CA_ST + 8, 0);
        lg("ATM cash steps: our hook is in, the GOT slot holds another mod's hook at %llx: left as it is", (unsigned long long)slot);
        return 1;
    }
    if (st == S_MIXED || st == S_FAIL) { lg("ATM cash steps: cave area at rva %x not free (state %d)", CA_CAVE, st); return -1; }
    if (st == S_ORIG && lines_write(gCA, N_LINES(gCA), 1)) { lg("ATM cash steps: cave write at rva %x FAILED", CA_CAVE); return -1; }
    struct ca_st s; memset(&s, 0, sizeof s);
    s.next = slot; s.mask = CA_MASK; s.stick = 1; s.y = 128;
    struct ca_st c;
    if (ca_wr(g_base + CA_ST, &s, sizeof s) || ca_rd(g_base + CA_ST, &c, sizeof c) || memcmp(&s, &c, sizeof s)) {
        lg("ATM cash steps: state write at rva %x FAILED", CA_ST); return -1;
    }
    if (own_site_write(g_pid, g_base + CA_GOT, &cave, 8) || ca_rd(g_base + CA_GOT, &chk, 8) || chk != cave) {
        if (g_own_gone) { lg("ATM cash steps: the game closed during the hook write"); return -1; }
        lg("ATM cash steps: GOT write FAILED (slot holds %llx)", (unsigned long long)chk); return -1;
    }
    if (slot == real) lg("ATM cash steps: pad hook in (calls scePadReadState %llx)", (unsigned long long)real);
    else lg("ATM cash steps: pad hook in, after another mod's hook at %llx (scePadReadState is %llx)",
            (unsigned long long)slot, (unsigned long long)real);
    return 0;
}

/* ---- which objects asm/cash_alloc.asm notes: the screens of the classes found (none: it only passes on) */
static void ca_watch(void) {
    uint64_t c[4] = { g_ca.vm.cls[CA_C_ATM], g_ca.vm.cls[CA_C_BM] };
    ca_wr(g_base + CA_AL_ST, c, sizeof c);
}
static int ca_watch_in(void) {            /* 0 = the object hook is in the game */
    struct ca_al z = {0};
    int s = live_state(gCAL, N_LINES(gCAL));
    if (s == 1) return 0;
    if (s < 0) { lg("ATM cash steps: rva %x is neither the game's nor ours: another mod uses it", gCAL[1].rva); return -1; }
    if (ca_wr(g_base + CA_AL_ST, &z, sizeof z) || live_write(gCAL, N_LINES(gCAL), 1)) {
        lg("ATM cash steps: object hook at rva %x FAILED", gCAL[1].rva); return -1;
    }
    return 0;
}

/* the pad hook out of the GOT slot again; it only passes input on when it has to stay */
static void ca_unhook(void) {
    uint64_t slot = 0, next = 0, cave = g_base + CA_CAVE, chk = 0;
    if (ca_rd(g_base + CA_GOT, &slot, 8) || ca_rd(g_base + CA_ST, &next, 8)) return;
    if (slot != cave || !next) { lg("ATM cash steps: off, the pad hook stays in (another mod's hook calls it)"); return; }
    if (own_site_write(g_pid, g_base + CA_GOT, &next, 8) || ca_rd(g_base + CA_GOT, &chk, 8) || chk != next)
        lg("ATM cash steps: off, the GOT slot could not be put back (the hook stays in and only passes input)");
}
/* both hooks in, from a clean start; returns as ca_apply */
static int ca_on(void) {
    int hint = g_ca.hint_shown;
    ca_reset();
    g_ca.hint_shown = hint;
    int r = ca_apply();
    if (own_gone(g_pid)) return -1;       /* it closed meanwhile: nothing more through its page tables */
    if (r == 0 || r == 1) {
        if (ca_watch_in()) { ca_unhook(); return -1; }
        g_ca.on = 1;
    }
    return r;
}
static void ca_stop(const char *why);
static void ca_off(void) {
    if (g_ca.drive) ca_stop("closed by the row");
    ca_reset();
    ca_wr32(g_base + CA_ST + 8, 0);
    ca_watch();
    if (live_write(gCAL, N_LINES(gCAL), 0)) lg("ATM cash steps: off, the object hook stays in (it only passes on)");
    ca_unhook();
}

/* ---- classes: the modules the heap's objects belong to, a slice per call */
static int ca_heap(void) {
    uint64_t hp = 0, hs = 0;
    if (ca_rd(g_base + CA_HEAP_PTR, &hp, 8) || hp < 0x10000000ull) return 0;
    if (ca_rd(g_base + CA_HEAP_SZ, &hs, 8) || hs < 0x100000ull || hs > 0x4000000ull || hp > UINT64_MAX - hs) return 0;
    if (hp != g_ca.vm.heap || hs != g_ca.vm.size) { g_ca.res_off = 0; g_ca.res_in = 0; memset(g_ca.seen, 0, sizeof g_ca.seen); }
    g_ca.vm.heap = hp; g_ca.vm.size = hs;
    return 1;
}
static int ca_known_cls(int i) { return g_ca.vm.cls[i] || (g_ca.refused >> i & 1); }
static int ca_all_found(void) {
    for (int i = 0; i < CA_NCLS; i++) if (!ca_known_cls(i)) return 0;
    return 1;
}
static int ca_seen(uint64_t p) {          /* 1 = looked at before in this pass */
    uint32_t k = (uint32_t)((p >> 3) * 0x9E3779B9u) & 2047u;
    for (uint32_t s = 0; s < 32; s++) {
        uint32_t j = (k + s) & 2047u;
        if (g_ca.seen[j] == p) return 1;
        if (!g_ca.seen[j]) { g_ca.seen[j] = p; return 0; }
    }
    return 0;
}
static void ca_module(const struct ca_mod *m) {   /* the classes this module has */
    if (ca_seen(m->base)) return;
    for (int i = 0; i < CA_NCLS; i++) {
        uint64_t c = ca_known_cls(i) ? 0 : ca_cls_find(ca_rd, m, &CA_CLS[i]);
        if (c == 1) {
            lg("ATM cash steps: the %s class in this game has another layout: not used", CA_CLS[i].name);
            g_ca.refused |= 1 << i;
        }
        if (c <= 1) continue;
        lg("ATM cash steps: %s class at %llx (module %llx)", CA_CLS[i].name, (unsigned long long)c, (unsigned long long)m->base);
        g_ca.vm.cls[i] = c;
        g_ca.search = 1;                  /* screens made before the hook knew the class */
        ca_watch();
    }
}
static void ca_resolve(int64_t until) {
    static uint8_t page[0x4000];
    struct ca_mod m;
    if (now_ms() < g_ca.res_at || !ca_heap()) return;
    if (!g_ca.res_off && !g_ca.res_in) {
        g_ca.res_t0 = now_ms();
        if (ca_mod_read(ca_rd, g_base + CA_MOD_VT, CA_MOD_VA, &m)) ca_module(&m);
    }
    while (!ca_all_found()) {
        if (now_ms() >= until) return;
        if (g_ca.res_off >= g_ca.vm.size) {      /* a whole pass without all of them: the game may still be loading */
            if (!g_ca.res_logged) lg("ATM cash steps: not every class found in a heap pass (%lld ms): still looking",
                                     (long long)(now_ms() - g_ca.res_t0));
            g_ca.res_logged = 1;
            g_ca.res_off = 0; g_ca.res_in = 0; memset(g_ca.seen, 0, sizeof g_ca.seen);
            g_ca.res_rest = !g_ca.res_rest ? CA_REST_MS : g_ca.res_rest * 2 > CA_REST_MAX ? CA_REST_MAX : g_ca.res_rest * 2;
            g_ca.res_at = now_ms() + g_ca.res_rest;
            return;
        }
        /* one 16 KB page at a time, read again on each call; res_in = where the last call stopped inside it */
        size_t n = g_ca.vm.size - g_ca.res_off < sizeof page ? (size_t)(g_ca.vm.size - g_ca.res_off) : sizeof page;
        if (ca_rd(g_ca.vm.heap + g_ca.res_off, page, n)) { g_ca.res_off += n; g_ca.res_in = 0; continue; }
        for (size_t i = g_ca.res_in; ; i += 8) {
            if (i + 8 > n) { g_ca.res_off += n; g_ca.res_in = 0; break; }
            uint64_t p = ca_u64(page, i);
            if (p < 0x080000000000ull || p >= 0x090000000000ull || (p & 7)) continue;
            if (i > g_ca.res_in && now_ms() >= until) { g_ca.res_in = i; return; }   /* time read only before a read */
            if (!ca_seen(p) && ca_mod_of(ca_rd, g_base + CA_MOD_VT, p, &m)) ca_module(&m);
        }
    }
    g_ca.res_off = 0; g_ca.res_in = 0; g_ca.res_rest = 0; memset(g_ca.seen, 0, sizeof g_ca.seen);
}

/* ---- the cash screens. Known ones are checked every call, which is cheap. New ones come from asm/cash_alloc.asm. One
   that disappears soon after it was made was probably moved (the clean-up empties the first 2 MB of the heap): only
   then, and once after the classes were found, a pass over the whole heap finds them, a slice per call.
   1 = an open picker (in g_ca.pk) */
static int ca_parse(uint64_t obj, struct ca_pick *o) {
    return ca_read_atm(ca_rd, &g_ca.vm, obj, o) || ca_read_buckme(ca_rd, &g_ca.vm, obj, o);
}
static int ca_is_screen(uint64_t cls) { return cls && (cls == g_ca.vm.cls[CA_C_ATM] || cls == g_ca.vm.cls[CA_C_BM]); }
static int ca_new_part(uint64_t obj) { return obj - g_ca.vm.heap < CA_NURSERY; }
static int ca_note(uint64_t obj) {        /* 0 = known now */
    uint64_t cls = 0;
    if (!ca_fits(&g_ca.vm, obj, 8) || ca_rd(obj, &cls, 8) || !ca_is_screen(cls)) return -1;
    for (int i = 0; i < g_ca.nknown; i++) if (g_ca.known[i].at == obj) return 0;
    if (g_ca.nknown == (int)(sizeof g_ca.known / sizeof g_ca.known[0]))
        memmove(g_ca.known, g_ca.known + 1, (size_t)--g_ca.nknown * sizeof g_ca.known[0]);   /* the oldest goes */
    g_ca.known[g_ca.nknown].at = obj;
    g_ca.known[g_ca.nknown++].moves_until = ca_new_part(obj) ? now_ms() + CA_MOVES_MS : 0;
    return 0;
}
static void ca_forget(int i) {
    memmove(g_ca.known + i, g_ca.known + i + 1, (size_t)(--g_ca.nknown - i) * sizeof g_ca.known[0]);
}
static int ca_look(int64_t until) {
    static uint8_t page[0x4000];
    struct ca_al a; struct ca_pick p;
    if (ca_rd(g_base + CA_AL_ST, &a, sizeof a)) return 0;
    uint32_t fresh = a.made - g_ca.made;
    if (fresh > 16) { g_ca.search = 1; fresh = 16; }
    for (; fresh; fresh--) if (ca_note(a.at[(a.made - fresh) & 15])) g_ca.search = 1;
    g_ca.made = a.made;
    int open = 0, settled = 0;            /* settled: outside the part of the heap objects are moved out of */
    for (int i = g_ca.nknown - 1; i >= 0; i--) {
        uint64_t cls = 0, at = g_ca.known[i].at;
        if (ca_rd(at, &cls, 8) || !ca_is_screen(cls)) {
            if (g_ca.known[i].moves_until > now_ms()) g_ca.search = 1;
            ca_forget(i);
            continue;
        }
        if (!ca_parse(at, &p)) continue;
        int s = !ca_new_part(at);
        if (!open || s > settled) { g_ca.pk = p; open = 1; settled = s; }
        else if (s == settled) open++;    /* two that look open: which one is on screen is not certain */
    }
    if (open) return open == 1;
    g_ca.skip = g_ca.fails = 0;           /* nothing open: the next picker starts afresh */
    if (!g_ca.search || now_ms() < g_ca.pass_at) return 0;
    if (!g_ca.sw_off) g_ca.pass_t0 = now_ms();
    while (now_ms() < until) {
        if (g_ca.sw_off >= g_ca.vm.size) {
            if (!g_ca.pass_logged) lg("ATM cash steps: first heap search %lld ms (%d cash screens)",
                                      (long long)(now_ms() - g_ca.pass_t0), g_ca.nknown);
            g_ca.pass_logged = 1;
            g_ca.search = 0; g_ca.sw_off = 0; g_ca.pass_at = now_ms() + CA_REST_MS;
            return 0;
        }
        size_t n = g_ca.vm.size - g_ca.sw_off < sizeof page ? (size_t)(g_ca.vm.size - g_ca.sw_off) : sizeof page;
        uint64_t at = g_ca.vm.heap + g_ca.sw_off;
        g_ca.sw_off += n;
        if (ca_rd(at, page, n)) continue;
        for (size_t i = 0; i + 8 <= n; i += 8) if (ca_is_screen(ca_u64(page, i))) ca_note(at + i);
    }
    return 0;
}

/* ---- hook state */
static int ca_mask(uint32_t mask) { return ca_wr32(g_base + CA_ST + 0x0C, mask); }
static uint32_t ca_base_mask(void) { return CA_MASK | (g_ca.kp.ready && g_ca.pk.kind == CA_ATM ? CA_TRIANGLE : 0); }
static int ca_set_active(int on) {
    struct ca_st s; uint32_t chk = 2;
    if (!on) {                            /* the hook still hides what is down now until it is let go */
        if (!ca_wr32(g_base + CA_ST + 0x2C, 0) && !ca_wr32(g_base + CA_ST + 8, 0)) return 0;
        lg("ATM cash steps: hook state write FAILED (active 0)");
        return -1;
    }
    if (ca_rd(g_base + CA_ST, &s, sizeof s)) { lg("ATM cash steps: hook state not readable"); return -1; }
    s.active = 1; s.mask = ca_base_mask(); s.stick = 1; s.y = 128; s.raw = 0; s.l2 = s.r2 = 0; s.prim = 0; s.pack = s.preq; s.lease = 0;
    if (ca_wr(g_base + CA_ST + 8, (uint8_t *)&s + 8, 0x30 - 8) ||   /* +0x08..+0x30: never the next pointer or the counter */
        ca_rd(g_base + CA_ST + 8, &chk, 4) || chk != 1) { lg("ATM cash steps: hook state write FAILED (active 1)"); return -1; }
    return 0;
}

/* ---- one step: hide the pad, look at it once more, then press until the amount is there */
enum { OP_NONE, OP_HIDE, OP_PRESS, OP_NEXT };
/* The size of the game's next step. BuckMe: what it had, a press adds $100. ATM: it looks like a key held for so long.
   Every frame without a key down clears it, and a stall makes it older (a second more is the next size), so it is
   written again until the game took the press; +0x78 last, because the game looks at that first. */
static int ca_size_set(const struct ca_pick *p) {
    int32_t now = 0;
    if (p->kind == CA_BUCKME) return ca_wr32(p->obj + CA_BM_STEP, (uint32_t)(g_ca.op.size - CA_BM_UNIT));
    if (ca_rd(g_base + CA_CLOCK, &now, 4)) return -1;
    return ca_wr32(p->obj + CA_AT_SINCE, (uint32_t)(now - g_ca.op.held)) || ca_wr32(p->obj + CA_AT_DIR, (uint32_t)g_ca.op.dir) ? -1 : 0;
}
/* The ATM made our step and may still see the key down: after a stall it would repeat it. With the last step ahead of
   its clock it does not, until the key comes up; that clears the fields. */
static void ca_no_repeat(const struct ca_pick *p) {
    int32_t now = 0;
    if (p->kind != CA_ATM || !p->dir || ca_rd(g_base + CA_CLOCK, &now, 4)) return;
    ca_wr32(p->obj + CA_AT_LAST, (uint32_t)(now + CA_NO_REPEAT_MS));
}
static void ca_size_clear(void) {         /* a size nothing used, if it is still there and the object still is the picker */
    uint64_t at = g_ca.pk.obj, cls = 0; int32_t dir = 0, last = 1, size = 0;
    if (ca_rd(at, &cls, 8) || !ca_is_screen(cls)) return;
    if (g_ca.pk.kind == CA_BUCKME) {
        if (!ca_rd(at + CA_BM_STEP, &size, 4) && size == g_ca.op.size - CA_BM_UNIT) ca_wr32(at + CA_BM_STEP, 0);
        return;
    }
    if (ca_rd(at + CA_AT_DIR, &dir, 4) || ca_rd(at + CA_AT_LAST, &last, 4)) return;
    if (dir == g_ca.op.dir && !last) { ca_wr32(at + CA_AT_DIR, 0); ca_wr32(at + CA_AT_SINCE, 0); }
}
static void ca_op_drop(void) {            /* no press comes any more; the amount is what the game made of it so far */
    if (!g_ca.op.phase) return;
    ca_wr32(g_base + CA_ST + 0x20, 0);
    if (g_ca.op.phase == OP_PRESS) ca_size_clear();
    g_ca.op.phase = OP_NONE;
    if (g_ca.op.typed && g_ca.pk.amount != g_ca.op.goal)
        notify("$%d was not entered. The amount is $%d.", (int)g_ca.op.goal, (int)g_ca.pk.amount);
}
static void ca_op_end(int64_t t) { ca_op_drop(); g_ca.done_ms = t; ca_mask(ca_base_mask()); }
static void ca_op_start(const struct ca_pick *p, int64_t by, const struct ca_st *s, int64_t t) {
    int64_t goal = p->amount + by;
    if (goal < p->min) goal = p->min;
    if (goal > p->max) goal = p->max;
    if (ca_hq_running()) { g_ca.health_at = 0; return; }   /* it came with the picker open: no step, and ca_tick hands over now */
    if (goal == p->amount || ca_mask(CA_MASK_ALL)) return;   /* no button or stick reaches the game until the step is done */
    memset(&g_ca.op, 0, sizeof g_ca.op);
    g_ca.op.phase = OP_HIDE; g_ca.op.start = p->amount; g_ca.op.goal = (int32_t)goal; g_ca.op.size = (int32_t)(by < 0 ? -by : by); g_ca.op.seq = s->seq; g_ca.op.t = t;
    g_ca.steps++;
}
enum { KP_NONE, KP_ASKED, KP_TYPING, KP_LET_GO };
static int ca_kp_withdraw(void) {         /* no number pad any more, unless the game is just opening it */
    uint32_t done = 0;
    return ca_rd(g_base + CA_KP_ST + 4, &done, 4) || ca_wr32(g_base + CA_KP_ST, done);
}
static void ca_stop(const char *why) {
    uint64_t cls = 0;
    ca_op_drop();
    /* a direction the game did not see come up would make its own next step a large one */
    if (g_ca.pk.kind == CA_ATM && !ca_rd(g_ca.pk.obj, &cls, 8) && ca_is_screen(cls)) ca_wr32(g_ca.pk.obj + CA_AT_DIR, 0);
    if (g_ca.kp.step == KP_ASKED) ca_kp_withdraw();
    if (g_ca.kp.step && g_ca.kp.typed >= 0) notify("$%d was not entered. The amount did not change.", (int)g_ca.kp.typed);
    g_ca.kp.step = KP_NONE;
    if (ca_set_active(0)) lg("ATM cash steps: the hook's own dead man gives the input back within a few seconds");
    lg("ATM cash steps: picker %s (amount $%d, opened at $%d, %d steps)", why, (int)g_ca.pk.amount, (int)g_ca.open_amt, g_ca.steps);
    g_ca.drive = 0; g_ca.miss_t = 0; g_ca.keys = (struct ca_buttons){0};
    g_ca.paused = g_ca.paused_logged = 0;
    g_ca.health_at = 0;                  /* a save load may come next: check the classes at once */
}
static void ca_op_failed(const char *why, int last, int64_t t) {   /* last = do not try again on this picker */
    lg("ATM cash steps: $%d to $%d: %s (amount $%d)", (int)g_ca.op.start, (int)g_ca.op.goal, why, (int)g_ca.pk.amount);
    ca_op_end(t);
    if (++g_ca.fails < 2 && !last) return;
    g_ca.skip = 1;
    ca_stop("left to the game");
}
static void ca_op_press(const struct ca_pick *p, const struct ca_st *s, int64_t t) {
    g_ca.op.phase = OP_PRESS; g_ca.op.taken = 0; g_ca.op.from = p->amount; g_ca.op.t = t;
    g_ca.op.dir = g_ca.op.goal > p->amount ? 1 : -1;
    if (p->kind == CA_ATM) {
        int i = ca_size(p, g_ca.op.goal);
        g_ca.op.size = CA_SIZES[i]; g_ca.op.held = i * 1000 + 50;
    }
    if ((g_ca.op.size > 1 && ca_size_set(p)) || ca_wr32(g_base + CA_ST + 0x20, g_ca.op.dir > 0 ? CA_RIGHT : CA_LEFT) ||
        ca_wr32(g_base + CA_ST + 0x24, s->preq + 1)) ca_op_failed("the press was not written", 0, t);
}
static void ca_op_tick(const struct ca_pick *p, const struct ca_st *s, int64_t t) {
    int late = t - g_ca.op.t > CA_TAKE_MS;
    if (g_ca.op.phase == OP_HIDE) {      /* a read after the mask went on shows what the game may still have seen before it */
        int64_t ago = t - g_ca.pressed_t;
        int resting = p->kind == CA_BUCKME && p->step && ago > CA_BM_REST_LO && ago < CA_BM_REST_HI;
        if (ca_others(s->raw, s->y)) ca_op_end(t);
        else if (s->seq != g_ca.op.seq && !p->dir && !resting) ca_op_press(p, s, t);
        else if (late) ca_op_failed("the game read no input", 0, t);
        return;
    }
    if (g_ca.op.phase == OP_NEXT) {      /* the game has to see the key up first */
        if (!p->dir && s->preq == s->pack) ca_op_press(p, s, t);
        else if (late) ca_op_failed("the key did not come up", 0, t);
        return;
    }
    g_ca.op.heard |= p->kind == CA_BUCKME && p->step >= g_ca.op.size;
    int made = ca_made(p, g_ca.op.from, g_ca.op.dir, g_ca.op.size);
    if (made < 0 && g_ca.op.typed && ++g_ca.op.others <= CA_OTHERS) {   /* a long stall makes a larger one: on to the amount from there */
        lg("ATM cash steps: the game made another step ($%d), going on to $%d", (int)p->amount, (int)g_ca.op.goal);
        ca_no_repeat(p);
        if (p->amount == g_ca.op.goal) { ca_op_end(t); return; }
        g_ca.op.phase = OP_NEXT; g_ca.op.t = t;
        return;
    }
    if (made < 0) { ca_op_failed("the game made another step", 1, t); return; }
    if (made) {
        ca_no_repeat(p);
        g_ca.fails = 0;
        if (p->amount == g_ca.op.goal || p->kind == CA_BUCKME) {   /* BuckMe stops at limits of its own */ ca_op_end(t); return; }
        if (made == 2 && ++g_ca.op.shorts > CA_SHORT) { ca_op_failed("the game only steps by $1", 1, t); return; }
        g_ca.op.phase = OP_NEXT; g_ca.op.t = t;
        return;
    }
    if (p->kind == CA_ATM && g_ca.op.size > 1 && !p->last) ca_size_set(p);
    if (!g_ca.op.taken) {
        if (s->preq == s->pack) { g_ca.op.taken = 1; g_ca.op.frames = 0; g_ca.op.t = g_ca.pressed_t = t; }
        else if (late) ca_op_failed("the game read no input", 0, t);
        return;
    }
    int32_t clock = 0;
    if (ca_rd(g_base + CA_CLOCK, &clock, 4)) return;
    if (clock != g_ca.op.clock) { g_ca.op.clock = clock; g_ca.op.frames++; }
    if (t - g_ca.op.t > CA_STALL_MS) { ca_op_failed("the game stood still", 1, t); return; }
    if (t - g_ca.op.t > CA_SETTLE_MS && g_ca.op.frames >= CA_SETTLE_FRAMES) {
        if (g_ca.op.again) { g_ca.op.again--; ca_op_press(p, s, t); return; }
        if (!g_ca.op.heard) { ca_op_failed("the game did not make the step", 0, t); return; }
        ca_input_end(&g_ca.keys);        /* the step grew and the amount stayed: BuckMe is at a limit */
        g_ca.fails = 0;
        ca_op_end(t);
    }
}

/* ---- keypad */
static void ca_kp_ready(void) { g_ca.kp.ready = live_state(gCAK, N_LINES(gCAK)) == 1; g_ca.kp.triangle = 1; }
static void ca_kp_ask(const struct ca_pick *p, int64_t t) {
    struct ca_kp k; char name[64];
    if (ca_rd(g_base + CA_KP_ST, &k, sizeof k) || k.ask != k.done || ca_mask(CA_MASK_ALL)) return;
    uint64_t at = g_base + CA_KP_ST;
    k = (struct ca_kp){ .ask = k.ask, .done = k.done, .type = 3 /* numbers */, .title = at + offsetof(struct ca_kp, name),
                        .len = CA_DIGITS, .who = 0xFFFFFFFFu /* the player's pad */ };
    snprintf(name, sizeof name, "%s: $%d to $%d", p->mode == 2 ? "Deposit" : "Withdraw", (int)p->min, (int)p->max);
    for (int i = 0; name[i]; i++) k.name[i] = (uint8_t)name[i];
    if (ca_wr(at + 0x10, (uint8_t *)&k + 0x10, sizeof k - 0x10) || ca_wr32(at, k.done + 1)) {
        lg("ATM cash steps: number pad request not written");
        ca_kp_withdraw(); ca_mask(ca_base_mask());
        return;
    }
    g_ca.kp.step = KP_ASKED; g_ca.kp.ask = k.done + 1; g_ca.kp.withdrawn = g_ca.kp.shown = 0; g_ca.kp.typed = -1;
    g_ca.kp.t = t; g_ca.kp.up_at = 0;
}
static void ca_kp_let_go(int64_t t) { g_ca.kp.step = KP_LET_GO; g_ca.kp.t = t; g_ca.kp.up_at = 0; }
/* the typed amount into the picker it was typed at, if that is still open with the same amount */
static void ca_kp_enter(const struct ca_st *s, int64_t t) {
    struct ca_pick p;
    if (!ca_parse(g_ca.pk.obj, &p)) { ca_stop("closed"); return; }
    if (!ca_same_picker(&g_ca.pk, &p) || p.amount != g_ca.pk.amount) { ca_stop("changed"); return; }
    int32_t v = g_ca.kp.typed;
    g_ca.kp.typed = -1; g_ca.kp.step = KP_NONE; g_ca.kp.triangle = 1;
    g_ca.keys = (struct ca_buttons){0}; g_ca.done_ms = g_ca.seq_ms = t; g_ca.pk = p;
    if (v >= 0 && (v < p.min || v > p.max)) {
        lg("ATM cash steps: $%d typed, outside $%d..$%d: nothing changed", (int)v, (int)p.min, (int)p.max);
        notify("$%d is not between $%d and $%d. The amount stays at $%d.", (int)v, (int)p.min, (int)p.max, (int)p.amount);
    } else if (v >= 0) {
        ca_op_start(&p, (int64_t)v - p.amount, s, t);
        if (g_ca.op.phase) { g_ca.op.typed = 1; g_ca.op.again = CA_KP_AGAIN; return; }
        if (v != p.amount) notify("$%d was not entered. The amount stays at $%d.", (int)v, (int)p.amount);
    }
    ca_mask(ca_base_mask());
}
static void ca_kp_tick(int64_t t) {
    struct ca_st s; struct ca_kb kb; uint32_t k[3]; uint8_t pz = 1, sys = 1;
    if (ca_wr32(g_base + CA_ST + 0x2C, 0) || ca_rd(g_base + CA_ST, &s, sizeof s) || ca_rd(g_base + CA_KB_STATE, &kb, sizeof kb) ||
        ca_rd(g_base + CA_KP_ST, k, sizeof k) || ca_rd(g_base + CA_PAUSED, &pz, 1) || ca_rd(g_base + CA_SYS_PAD, &sys, 1)) return;
    if (!s.active) { ca_stop("given back by the hook (the payload did not check in for a while)"); return; }
    int typing = kb.state == 0 || kb.open;
    if (g_ca.kp.step == KP_ASKED) {
        if (g_ca.kp.withdrawn ? typing : k[1] == g_ca.kp.ask && !k[2]) {
            g_ca.kp.step = KP_TYPING;
        } else if (k[1] == g_ca.kp.ask) {
            lg("ATM cash steps: the number pad did not open (%x)", k[2]);
            ca_kp_let_go(t);
        } else if (t - g_ca.kp.t > CA_KP_ASK_MS && !g_ca.kp.withdrawn) {
            if (ca_kp_withdraw()) return;
            g_ca.kp.withdrawn = 1; g_ca.kp.t = t;
        } else if (g_ca.kp.withdrawn && t - g_ca.kp.t > CA_KP_UP_MS) {
            lg("ATM cash steps: the game's main loop did not open the number pad");
            ca_kp_let_go(t);
        }
        return;
    }
    if (g_ca.kp.step == KP_TYPING) {
        uint16_t text[CA_DIGITS + 1] = {0};
        if (typing) {                              /* the system has the pad while it shows one; without it the pad is gone */
            g_ca.kp.shown |= sys;
            if (sys) g_ca.kp.up_at = 0;
            else if (!g_ca.kp.up_at) g_ca.kp.up_at = t;
            else if (t - g_ca.kp.up_at >= (g_ca.kp.shown ? CA_KP_GONE_MS : CA_KP_OLD_MS)) ca_stop("left (the number pad is gone)");
            return;
        }
        if (kb.state == 1 && !ca_rd(g_base + CA_KB_TEXT, text, sizeof text)) g_ca.kp.typed = ca_typed(text);
        lg("ATM cash steps: number pad closed (state %u, $%d)", kb.state, (int)g_ca.kp.typed);
        if (text[0] && g_ca.kp.typed < 0) notify("That is not a whole number. The amount stays at $%d.", (int)g_ca.pk.amount);
        ca_kp_let_go(t);
        return;
    }
    if (g_ca.kp.ask == k[1] && !k[2] && typing) { g_ca.kp.step = KP_TYPING; g_ca.kp.typed = -1; g_ca.kp.up_at = 0; return; }   /* the game had it typed again */
    if (t - g_ca.kp.t > CA_KP_OLD_MS) { ca_stop("left (a button or the system kept the pad after the number pad)"); return; }
    if (s.raw || s.l2 >= CA_TRIG_OFF || s.r2 >= CA_TRIG_OFF || sys || kb.overlay || pz) { g_ca.kp.up_at = 0; return; }
    if (!g_ca.kp.up_at) { g_ca.kp.up_at = t; g_ca.kp.seq = s.seq; return; }
    if (t - g_ca.kp.up_at >= CA_KP_UP_MS && s.seq - g_ca.kp.seq >= 4) ca_kp_enter(&s, t);
}

/* every 4 ms while a picker is open, every ms during a step */
static void ca_fast(void) {
    struct ca_pick p; struct ca_st s;
    if (!g_ca.drive) return;
    int64_t t = now_ms();
    if (g_ca.kp.step) { ca_kp_tick(t); return; }
    if (!ca_parse(g_ca.pk.obj, &p)) {
        if (!g_ca.miss_t) g_ca.miss_t = t;
        else if (t - g_ca.miss_t >= CA_MISS_MS) ca_stop("closed");
        return;
    }
    if (!ca_same_picker(&g_ca.pk, &p)) { ca_stop("changed"); return; }
    g_ca.miss_t = 0; g_ca.pk = p;
    uint8_t pz = 0;
    if (ca_rd(g_base + CA_PAUSED, &pz, 1)) return;
    if (pz) {                                      /* paused: the keys go back to the game, no step */
        if (!g_ca.paused) {
            ca_op_drop();
            g_ca.paused = 1; g_ca.keys = (struct ca_buttons){0};
            if (ca_set_active(0)) { ca_stop("left (paused)"); return; }
            if (!g_ca.paused_logged) lg("ATM cash steps: game paused over the picker: its keys go back to the game until it resumes (logged once per picker)");
            g_ca.paused_logged = 1;
        }
        return;
    }
    if (g_ca.paused) {                             /* resumed: drive again from a clean state */
        ca_kp_ready();                              /* its row may have been switched in the menu */
        if (ca_set_active(1)) { ca_stop("left (after a pause)"); return; }
        g_ca.paused = 0; g_ca.keys = (struct ca_buttons){0}; g_ca.done_ms = t; g_ca.seq_ms = t;
        return;
    }
    if (ca_wr32(g_base + CA_ST + 0x2C, 0) || ca_rd(g_base + CA_ST, &s, sizeof s)) return;   /* dead man back to 0 */
    if (!s.active) { ca_stop("given back by the hook (the payload did not check in for a while)"); return; }
    if (g_ca.op.phase) { ca_op_tick(&p, &s, t); return; }
    if (s.seq != g_ca.seq_last) { g_ca.seq_last = s.seq; g_ca.seq_ms = t; }
    if (t - g_ca.seq_ms > 200) { g_ca.keys = (struct ca_buttons){0}; return; }
    if (g_ca.kp.ready && p.kind == CA_ATM) {
        int was = g_ca.kp.triangle;
        g_ca.kp.triangle = (s.raw & CA_TRIANGLE) != 0;
        if (s.raw == CA_TRIANGLE && !was && !ca_others(0, s.y)) { ca_kp_ask(&p, t); return; }
    }
    const int32_t *step = CA_SCREENS[p.kind].step;
    int key = ca_input(&g_ca.keys, s.raw, s.l2, s.r2, t, ca_others(s.raw, s.y) || s.preq != s.pack || p.dir || t - g_ca.done_ms < CA_GAP_MS);
    if (key) ca_op_start(&p, key < 0 ? -step[-key - 1] : step[key - 1], &s, t);
}

/* every 50 ms while the game runs and the hooks are in */
static void ca_tick(void) {
    if (!g_ca.on || g_ca.hq) return;
    int64_t t = now_ms();
    if (t >= g_ca.health_at) {                       /* every 2 s, and right after a picker closed */
        g_ca.health_at = t + 2000;
        if (ca_hq_running()) {
            g_ca.hq = 1;
            if (g_ca.drive) ca_stop("handed over");
            lg("ATM cash steps: HQ Cash Control is running: it has the ATM, ours stays out this game");
            return;
        }
        uint64_t hp = 0, hs = 0, h[2]; int moved = 0;
        for (int i = 0; i < CA_NCLS; i++)
            moved |= g_ca.vm.cls[i] && (ca_rd(g_ca.vm.cls[i] + 0x10, h, 16) || h[0] != CA_CLS[i].h1 || (uint32_t)h[1] != CA_CLS[i].h2);
        if (g_ca.vm.heap && (moved || ca_rd(g_base + CA_HEAP_PTR, &hp, 8) || hp != g_ca.vm.heap ||
                             ca_rd(g_base + CA_HEAP_SZ, &hs, 8) || hs != g_ca.vm.size)) {
            if (g_ca.vm.cls[CA_C_ATM]) lg("ATM cash steps: the script heap or a module moved (save load): looking again");
            if (g_ca.drive) ca_stop("lost");
            memset(&g_ca.vm, 0, sizeof g_ca.vm); memset(g_ca.seen, 0, sizeof g_ca.seen); g_ca.refused = 0;
            g_ca.nknown = 0; g_ca.search = 0; g_ca.sw_off = 0; g_ca.pass_at = 0;
            g_ca.res_off = 0; g_ca.res_in = 0; g_ca.res_at = 0; g_ca.res_rest = 0; g_ca.res_logged = 0;
            ca_watch();
        }
        struct ca_st s;
        if (!ca_rd(g_base + CA_ST, &s, sizeof s)) {
            if (s.active && !g_ca.drive) { lg("ATM cash steps: hook was hiding input with no picker open: cleared"); ca_set_active(0); }
            /* only once the classes are found: while the game loads it reads no pad for seconds */
            if (g_ca.vm.cls[CA_C_ATM] && s.calls == g_ca.calls_last && !g_ca.calls_logged) {
                lg("ATM cash steps: the hook was not called for 2 s (calls %llu): not in the pad read chain?", (unsigned long long)s.calls);
                g_ca.calls_logged = 1;
            }
            g_ca.calls_last = s.calls;
        }
    }
    if (g_ca.drive) return;
    if (!ca_all_found()) ca_resolve(t + CA_SLICE_MS);    /* a screen whose classes are there works without the others */
    if (!ca_look(t + CA_SLICE_MS) || g_ca.skip) return;
    uint8_t pz = 0;
    if (ca_rd(g_base + CA_PAUSED, &pz, 1) || pz) return;   /* paused: start driving once the game resumes */
    ca_kp_ready();
    if (ca_set_active(1)) { g_ca.on = 0; lg("ATM cash steps: off for this game (the hook state cannot be written)"); return; }
    g_ca.drive = 1; g_ca.miss_t = 0; g_ca.steps = 0; g_ca.open_amt = g_ca.pk.amount; g_ca.keys = (struct ca_buttons){0}; g_ca.done_ms = 0;
    g_ca.op.phase = OP_NONE; g_ca.seq_ms = t;
    const struct ca_screen *n = &CA_SCREENS[g_ca.pk.kind];
    if (!(g_ca.hint_shown >> g_ca.pk.kind & 1)) {
        notify("%s steps\nD-pad Left / Right $%d, L1 / R1 $%d, L2 / R2 $%d%s", n->name, (int)n->step[0], (int)n->step[1], (int)n->step[2],
               ca_base_mask() & CA_TRIANGLE ? "\nTriangle: type the amount" : "");
        g_ca.hint_shown |= 1 << g_ca.pk.kind;
    }
    lg("ATM cash steps: %s %spicker open at %llx (amount $%d, range $%d..$%d)", n->name,
       g_ca.pk.mode == 2 ? "deposit " : g_ca.pk.mode == 4 ? "withdraw " : "",
       (unsigned long long)g_ca.pk.obj, (int)g_ca.pk.amount, (int)g_ca.pk.min, (int)g_ca.pk.max);
}
