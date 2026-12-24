/* Our own pictures in the game's UI: Custom's in the radio wheel, and with Uncensored those of the Coke Baggie and the two Manifesticks, whose own
 * pictures are not in the files of this copy.
 * The items wheel takes an item's picture from the game's item database, as a key. The payload (../bagpic.h) writes a marked key over
 * the item's there: the cigarettes' with one bit changed that the game's list of files does not look at, another bit for each item. So the
 * game finds, loads and measures the cigarettes' picture, and only the way in at the end tells them apart: it hands over our own texture for a marked key.
 * Custom's works the same way: a station's key with a bit changed, in the game's table of stations (../radio_runtime.h). The station itself keeps its own.
 * A marked key must not reach the game's loading, which knows a loaded file by its real key alone and would never forget the marked one
 * (request_entry). No picture of the game changes, and nothing happens before ours are ready.
 * Hooks (stub.asm): a call at the start of the UI picture's draw function, where our pictures are made, one after another; the call that sorts the keys
 * of a request to load files; the call that wraps a texture for the UI.
 */
typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
#define GAME extern __attribute__((visibility("hidden")))
#define AT(p, off, type) (*(type *)((p) + (off)))

enum { ITEMS = 3, CUSTOM = ITEMS, PICTURES };
struct shown {                                                   /* one picture; ../own_pic.h struct bp_shown */
    volatile u64 image, ui, texture;                             /* +00 the image; its texture as the UI and as the GPU know it */
    volatile u32 asked, handed, refused;                         /* +18 its marked key in requests; textures handed over, or not because it is gone */
    u32 a; u64 payloads[3];                                      /* +28 the payload's own notes */
};
struct state {                                                   /* ../own_pic.h struct bp_state reads and writes this */
    volatile u32 req, done;                                      /* +00 req: 1 = make the image, 3 = make its texture; done: 1, 3, 4 = failed */
    volatile u64 real;                                           /* +08 the cigarettes' key; once set it stays, the UI may still hold a marked one */
    volatile u64 manager;                                        /* +10 the game's texture manager */
    volatile u32 runs, which;                                    /* +18 pictures drawn; the one that is to be made */
    volatile u64 custom, station;                                /* +20 Custom's marked key, 0 = none yet; the station's it is made of */
    u64 free[2];
    struct shown item[PICTURES];                                  /* +40 */
};
_Static_assert(sizeof(struct shown) == 0x40 && sizeof(struct state) == 0x140, "own_pic.h struct bp_state, stub.asm, caves.map");
GAME struct state S;
GAME u64 make_image(u64, u64, u64 *, u64, u64, u64), make_texture(u64 image, u64 manager);

void work(void) {                                                /* a step of one picture. The payload fills it in between */
    struct shown *t = &S.item[S.which];
    if (S.req == 1 && __atomic_exchange_n(&S.req, 2u, __ATOMIC_ACQ_REL) == 1) {
        u64 size = 0x80ull << 32 | 0x80, image = make_image(1, 1, &size, 0, 0, 0);
        if (image) __atomic_add_fetch(&AT(image, 8, u32), 1u, __ATOMIC_ACQ_REL);   /* ours: never released */
        t->image = image;
        __atomic_store_n(&S.done, image ? 1u : 4u, __ATOMIC_RELEASE);
    } else if (S.req == 3 && !AT(S.manager, 0x48, u64)           /* 0 = made by the thread that asks; else it would wait for another */
               && __atomic_exchange_n(&S.req, 4u, __ATOMIC_ACQ_REL) == 3) {
        t->ui = make_texture(t->image, S.manager);
        __atomic_store_n(&S.done, 3u, __ATOMIC_RELEASE);
    }
}
