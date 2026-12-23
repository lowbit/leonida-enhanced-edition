/* The game plays another item's action for a baggie. Its script hands the native that is asked for an item's action, and the one that starts it, a struct
 * {item, action, prop, key, ...}. The key, the tag of the item, chooses the animation; the baggie's own leads to one that never comes to its end. Here only
 * the key becomes another item's: the item is still the baggie, so the game reports the use of a baggie and its script gives what a baggie gives.
 * The script's struct is not touched, the native gets a copy. Both take the script lock first and keep it to their end, so one copy is enough. */
enum { OWN_KEY = 0x51A934CE };
static int for_baggie(const struct call *c) {
    const u32 *what = c->args ? (const u32 *)c->args[2] : 0;
    return what && what[0] == BAGGIE && what[3] == OWN_KEY;
}
static void with_key(struct call *c, u32 *copy, u32 key) {       /* copy: 0x60 bytes, all the script fills and the natives read */
    const u32 *what = (const u32 *)c->args[2];
    for (u32 i = 0; i < 0x60 / 4; i++) copy[i] = what[i];
    copy[3] = key;
    ((u64 *)c->args)[2] = (u64)copy;
}
