/* row_pics.c: every picture of rowpics/ is read as it will be on the console, and what is no picture of ours is refused. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "../row_pics.c"
static uint8_t px[RP_W * RP_H * 4 + 64];
static struct row_jpg load(const char *row, int i) {
    char p[96]; snprintf(p, sizeof p, "rowpics/%s/%d.jpg", row, i);
    FILE *f = fopen(p, "rb"); if (!f) return (struct row_jpg){ 0, 0 };
    uint8_t *b = malloc(1 << 20); size_t n = fread(b, 1, 1 << 20, f); fclose(f); assert(n > 1000 && n < 100000);
    return (struct row_jpg){ b, (uint32_t)n };
}
int main(void) {
    static const char *const rows[3] = { "color_filter", "jason_look", "lucia_look" }; static const int most[3] = { 18, 11, 5 };
    int n = 0; uint32_t bytes = 0; static uint8_t first[RP_W * RP_H * 4];
    for (uint32_t r = 0; r < 3; r++) for (uint32_t i = 0; i < 19; i++) ROW_JPGS[r][i] = load(rows[r], (int)i);
    for (uint32_t r = 0; r < 3; r++) for (uint32_t i = 0; i < 19; i++) {
        memset(px, 0x5A, sizeof px);
        int ok = row_pic(r, i, px); assert(ok == (i <= (uint32_t)most[r])); if (!ok) continue;
        for (int k = 0; k < 64; k++) assert(px[RP_W * RP_H * 4 + k] == 0x5A);                /* not a byte too many */
        for (int k = 3; k < RP_W * RP_H * 4; k += 4) assert(px[k] == 255);                   /* nothing of the menu shines through */
        if (!i) memcpy(first, px, sizeof first); else assert(memcmp(first, px, sizeof first));   /* each setting its own */
        n++; bytes += ROW_JPGS[r][i].n;
    }
    assert(!row_pic(3, 0, px) && !row_pic(0, 19, px) && !row_pic(~0u, ~0u, px) && !row_pic(1, 12, px));
    /* cut off, no JPEG at all, another size: no picture, or a whole one of the right size */
    struct row_jpg was = ROW_JPGS[0][0]; uint8_t *b = malloc(was.n);
    for (uint32_t cut = 0; cut < was.n; cut += 1 + was.n / 97) { memcpy(b, was.data, was.n); ROW_JPGS[0][0] = (struct row_jpg){ b, cut }; row_pic(0, 0, px); }
    srand(7);
    for (int t = 0; t < 300; t++) { memcpy(b, was.data, was.n); for (int k = 0; k < 1 + t % 9; k++) b[(uint32_t)rand() % was.n] = (uint8_t)rand(); ROW_JPGS[0][0] = (struct row_jpg){ b, was.n }; row_pic(0, 0, px); }
    memset(b, 0, was.n); assert(!row_pic(0, 0, px));
    memcpy(b, was.data, was.n); uint32_t at = 2; while (b[at + 1] != 0xC0) at += 2 + (uint32_t)(b[at + 2] << 8 | b[at + 3]);
    b[at + 6]--; assert(!row_pic(0, 0, px));
    printf("%d pictures, %u KB\n", n, bytes >> 10);
    return 0;
}
