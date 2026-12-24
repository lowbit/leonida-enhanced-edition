/* A text of the game's UI that is on the screen keeps the string it was made with. The game makes a text without arguments once: as long as somebody holds
   it, whoever asks for the same key gets the same one, and with it the string pointer it took from the text object at the start (01.003.001 0x28BD140).
   So Custom's first view in a game, made before our label was there, showed "Custom" alone until the wheel closed, whatever was refreshed (console
   2026-12-24). held_text_move gives such a text our string. Included by radio_runtime.h; tests/test_held_text.c. */
#ifndef LEONIDA_HELD_TEXT_H
#define LEONIDA_HELD_TEXT_H
#include "data_radio.h"

struct held_text { uint64_t vt; uint16_t owners; uint8_t a[6]; uint64_t str, b[2]; uint32_t key; uint8_t kind, c[2], flags; };
struct held_pool { uint64_t at; uint32_t size, count; uint64_t used[2]; };
_Static_assert(sizeof(struct held_text) == 0x30 && offsetof(struct held_text, str) == 0x10 && offsetof(struct held_text, flags) == 0x2f, "the game's text");
#define HELD_BORROWED 4                       /* flags: the string is somebody else's, the game never frees it */
#define HELD_MOST     0x10000u                /* a bigger pool is not one we know */

static int held_text_is(const struct held_text *t, uint32_t key, uint64_t from) {
    return t->vt == g_base + HELD_TEXT_VT && t->owners && t->key == key && t->str == from && (t->flags & HELD_BORROWED);
}
/* every text of this key that is held and has the string at from gets the one at to; how many. Looked for while the game runs, but a text can be let go and
   its place taken for another one at any time: so the last look and the write are made with the game stopped, 10 ms. */
static int held_text_move(uint32_t key, uint64_t from, uint64_t to) {
    static struct held_text t[256];
    struct held_pool p = { 0 }; struct held_text now; uint64_t pool = 0, at[8]; int found = 0, moved = 0;
    if (rc_rd(g_base + HELD_TEXTS, &pool, 8) || !pool || rc_rd(pool, &p, sizeof p) || !p.at || p.at & 7 || p.size != sizeof *t || p.count > HELD_MOST) {
        if (!own_gone(g_pid)) lg("Radio inject: the game's pool of texts is not as we know it (%llx: %u places, %u bytes each): an open wheel shows the song after it was closed", (unsigned long long)pool, p.count, p.size);
        return 0;
    }
    for (uint32_t i = 0, n; i < p.count; i += n) {
        n = p.count - i < 256 ? p.count - i : 256;
        if (rc_rd(p.at + i * sizeof *t, t, n * sizeof *t)) { own_gone(g_pid); return 0; }   /* the caller asks whether it closed */
        for (uint32_t k = 0; k < n; k++) if (held_text_is(&t[k], key, from) && found < 8) at[found++] = p.at + (i + k) * sizeof *t;
    }
    lg("Radio inject: %u places in the game's pool of texts, %d with Custom's old string", p.count, found);
    if (!found || game_stop()) return 0;
    for (int i = 0; i < found; i++)
        if (!phys_rw(at[i], &now, sizeof now, 0) && held_text_is(&now, key, from)) moved += !phys_rw(at[i] + offsetof(struct held_text, str), &to, 8, 1);
    game_cont();
    return moved;
}
#endif
