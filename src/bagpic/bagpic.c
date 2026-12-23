/* Uncensored: a picture for the Coke Baggie, whose own picture is not in the files of this copy.
 * The items wheel takes an item's picture from the game's item database, as a key. The payload (../bagpic.h) writes a marked key over
 * the baggie's there: the cigarettes' with one bit changed that the game's list of files does not look at. So the game finds, loads and
 * measures the cigarettes' picture, and only the way in at the end tells the two apart: it hands over our own texture for the marked key.
 * The marked key must not reach the game's loading, which knows a loaded file by its real key alone and would never forget the marked one
 * (request_entry). No picture of the game changes, and nothing happens before ours is ready.
 * Hooks (stub.asm): a call at the start of the UI picture's draw function, where our picture is made once; the call that sorts the keys of a
 * request to load files; the call that wraps a texture for the UI.
 */
typedef unsigned short u16; typedef unsigned int u32; typedef unsigned long long u64;
#define GAME extern __attribute__((visibility("hidden")))
#define AT(p, off, type) (*(type *)((p) + (off)))

struct state {                                                   /* ../bagpic.h struct bp_state reads and writes this */
    volatile u32 req, done;                                      /* +00 req: 1 = make the image, 3 = make its texture; done: 1, 3, 4 = failed */
    volatile u64 marked;                                         /* +08 the marked key; once set it stays, the UI may still hold it */
    volatile u64 image, manager, ui, texture;                    /* +10 the image; the game's texture manager; the texture as the UI and as the GPU know it */
    volatile u32 runs, asked, handed, refused;                   /* +30 pictures drawn; marked keys in requests; textures handed over, or not because it is gone */
    u64 payloads[9];                                             /* +40 the payload's own notes */
};
_Static_assert(sizeof(struct state) == 0x88, "bagpic.h struct bp_state, caves.map");
GAME struct state S;
GAME u64 make_image(u64, u64, u64 *, u64, u64, u64), make_texture(u64 image, u64 manager);

void work(void) {                                                /* once: our picture. The payload fills it in between */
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
