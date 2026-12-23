/* Uncensored: a picture for the Coke Baggie. The game asks for one by its key, and this copy has no file for that key, so the
 * tile stays empty. A picture in the game's UI is an element with a value {texture dictionary, name in it, key}; the value is
 * read when the element is measured and drawn. look() stands before both reads and puts another key where the missing one is:
 * that of a picture which is there, with one bit changed that the game's list of files does not look at. So the game loads and
 * measures the other one, and wrap_entry (stub.asm) knows the baggie by the changed bit and hands over our own texture.
 * No picture of the game changes, and nothing happens before ours is ready.
 * Hooks (stub.asm): a call at the start of the element's draw function, the start of its measure function, the call that wraps
 * a texture for the UI. All run on the game's UI threads.
 */
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
#define GAME extern __attribute__((visibility("hidden")))
#define AT(p, off, type) (*(type *)((u8 *)(p) + (off)))
#define SEEN 48

struct state {                                                   /* ../bagpic.h struct bp_state reads and writes this */
    volatile u32 runs, req, done, swaps;                         /* +00 req: 1 = make the image, 3 = make its texture; done: 1, 3, 4 = failed */
    volatile u64 missing, instead;                               /* +10 the baggie's key and what stands in for it, 0 = leave all as it is */
    volatile u64 image, manager, ui, texture;                    /* +20 the image; the game's texture manager; the texture as the UI and as the GPU know it */
    volatile u32 handed, refused, seen, learn;                   /* +40 textures handed over, or not because it is gone; learn: 1 = note what the open wheel asks for */
    struct seen { u64 key, file; u32 name, size, known, times; } at[SEEN];   /* +50 */
};
_Static_assert(sizeof(struct state) == 0x650, "bagpic.h struct bp_state, caves.map");
GAME struct state S;
GAME u32 UI_FLAGS;                                               /* bit 2: a wheel is open */
GAME u8 VALUE_VT[], SIZES[];
GAME u8 *file_of(u64 key);                                       /* the game's list of files, 0 = not in this copy */
GAME u64 make_image(u64, u64, u64 *, u64, u64, u64), make_texture(u64 image, u64 manager);

static void work(void) {                                         /* once: our picture. The payload fills it in between */
    if (S.req == 1 && __atomic_exchange_n(&S.req, 2u, __ATOMIC_ACQ_REL) == 1) {
        u64 size = 0x80ull << 32 | 0x80, image = make_image(1, 1, &size, 0, 0, 0);
        if (image) __atomic_add_fetch(&AT(image, 8, u32), 1u, __ATOMIC_ACQ_REL);   /* ours: never released */
        S.image = image;
        __atomic_store_n(&S.done, image ? 1u : 4u, __ATOMIC_RELEASE);
    } else if (S.req == 3 && !AT(S.manager, 0x48, u64)           /* 0 = made by the thread that asks; else it would wait for another */
               && __atomic_exchange_n(&S.req, 4u, __ATOMIC_ACQ_REL) == 3) {
        S.ui = make_texture(S.image, S.manager);
        __atomic_store_n(&S.done, 3u, __ATOMIC_RELEASE);
    }
}
static void note(u64 key, u64 file, u32 name) {                  /* for a build that has to find the keys */
    u32 n = S.seen;
    for (u32 i = 0; i < n && i < SEEN; i++) if (S.at[i].key == key && S.at[i].file == file && S.at[i].name == name) { S.at[i].times++; return; }
    if (n >= SEEN) return;
    n = __atomic_fetch_add(&S.seen, 1u, __ATOMIC_ACQ_REL);
    if (n >= SEEN) return;
    const u8 *f = key ? file_of(key) : 0;
    S.at[n].file = file; S.at[n].name = name;
    S.at[n].size = f ? AT(SIZES + (AT(f, 0, u32) & 0xFFF) * 0x38ull, 8, u32) : 0;
    S.at[n].known = f ? 1 : key ? 2 : 3;
    S.at[n].times = 1;
    __atomic_store_n(&S.at[n].key, key, __ATOMIC_RELEASE);
}
static void one(u64 *file, u32 *name, u64 *key) {
    if (S.learn && (UI_FLAGS & 4) && (*key || *file)) note(*key, *file, *name);
    if (*key && *key == S.missing && S.instead && file_of(S.instead)) { *key = S.instead; S.swaps++; }
}
void look(u8 *element) {
    S.runs++;
    if (S.req) work();
    one(&AT(element, 0x188, u64), &AT(element, 0x190, u32), &AT(element, 0x198, u64));
    u8 *list = AT(element, 0x88, u8 *);                          /* values bound to it: +0 pointers, +8 how many */
    for (u32 i = 0, n = list ? AT(list, 8, u16) : 0; i < n; i++) {
        u8 *v = AT(list, 0, u8 **)[i];
        if (v && AT(v, 0, u8 *) == VALUE_VT) one(&AT(v, 8, u64), &AT(v, 0x10, u32), &AT(v, 0x18, u64));
    }
}
