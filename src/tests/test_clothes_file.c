/* clothes.txt, the payload side of No clothing: nc_read, nc_write and nc_tick of clothes.h against real files and a
   simulated game state. This test cuts the section out of it, and compiles and
   runs itself a second time with that section included (NC_SOURCE) and a scratch folder in place of /data (DIR_). */
#define _GNU_SOURCE
#include <assert.h>
#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef NC_SOURCE
int main(void) {
    static char text[1 << 20], cmd[1024];
    char path[512], dir[] = "/tmp/clothes-XXXXXX";
    snprintf(path, sizeof path, "%s", __FILE__);
    char *slash = strstr(path, "tests/test_clothes_file.c");
    assert(slash);
    strcpy(slash, "clothes.h");
    FILE *f = fopen(path, "r");
    assert(f);
    size_t n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    char *from = strstr(text, "#define NC_S "), *to = from ? strstr(from, "\nstatic void nc_new_game(") : NULL;
    assert(from && to && mkdtemp(dir));                        /* the section moved: adjust the two markers */
    snprintf(path, sizeof path, "%s/section.c", dir);
    f = fopen(path, "w");
    assert(f && fwrite(from, 1, (size_t)(to - from) + 1, f) == (size_t)(to - from) + 1 && !fclose(f));
    snprintf(cmd, sizeof cmd, "cc -std=c11 -Wall -Wextra -Werror -O2 '-DNC_SOURCE=\"%s\"' '-DDIR_=\"%s\"' '%s' -o %s/run && %s/run",
             path, dir, __FILE__, dir, dir);
    int r = system(cmd);
    snprintf(cmd, sizeof cmd, "rm -rf %s", dir);
    assert(!system(cmd));
    return r != 0;
}
#else

static uint64_t g_base = 0x400000;
static int g_own = 1, row = 1, notes, game_down;
static int g_on[1] = {1}, g_cfg[1] = {1}, stored = 1;
static int cfg_index(const char *name) { assert(!strcmp(name, "No clothing")); return 0; }
static int cfg_set(const char *name, int v) { stored = v; return cfg_index(name); }
static char last_note[512];
static unsigned char mem[0x800];
static void (*between_reads)(void);                            /* the game side runs between two reads of the payload */
static void lg(const char *f, ...) { (void)f; }
static void notify(const char *f, ...) { va_list a; va_start(a, f); vsnprintf(last_note, sizeof last_note, f, a); va_end(a); notes++; }
static int live_get(const char *name) { assert(!strcmp(name, "No clothing")); return row; }
static void (*before_off)(void);                               /* the game side runs just before the row's sites go back */
static int live_set(const char *name, int v) {
    assert(!strcmp(name, "No clothing"));
    if (!v && before_off) { void (*f)(void) = before_off; before_off = NULL; f(); }
    row = v;
    return 0;
}
static int phys_rw(uint64_t a, void *p, size_t n, int wr) {
    uint64_t off = a - g_base - 0xE813000u;
    assert(off < sizeof mem && n <= sizeof mem - off);
    if (game_down) return -1;
    if (wr) memcpy(mem + off, p, n); else memcpy(p, mem + off, n);
    if (!wr && between_reads) { void (*f)(void) = between_reads; between_reads = NULL; f(); }
    return 0;
}
static void check_ran(const char *name, uint32_t count) { (void)name; (void)count; }
#include NC_SOURCE

#define G ((struct ncst *)mem)
#define NEW_FILE NC_FILE ".new"

static struct ncwho sample[2];                                 /* Jason 3 pieces, Lucia 40 */
static void fill(void) {
    memset(sample, 0, sizeof sample);
    sample[0].count = 3; sample[0].left = 1; sample[0].undressed = 1; sample[1].count = NC_PIECES; sample[1].left = 2;
    for (int n = 0; n < 2; n++)
        for (uint32_t i = 0; i < sample[n].count; i++)
            for (uint32_t k = 0; k < 3; k++) sample[n].list[i][k] = 0x864B03AEu * (i + 1) + 0x01010101u * k + (uint32_t)n;
}
static void put(const char *data, size_t n) { FILE *f = fopen(NC_FILE, "w"); assert(f && fwrite(data, 1, n, f) == n && !fclose(f)); }
static size_t get(char *data, size_t max) { FILE *f = fopen(NC_FILE, "r"); assert(f); size_t n = fread(data, 1, max, f); fclose(f); return n; }
static int exists(const char *p) { struct stat s; return !lstat(p, &s); }
static int is_empty(int n) { static const struct ncwho none; return !memcmp(&g_nc_disk[n], &none, sizeof none); }
static int is_sample(int n) { return nc_same(&g_nc_disk[n], &sample[n]); }
static void read_text(const char *t) { put(t, strlen(t)); memset(g_nc_disk, 0xAA, sizeof g_nc_disk); nc_read(); }

static void new_game(void) {                                   /* as game_loop does, with a fresh game */
    memset(mem, 0, sizeof mem); memset(&g_nc, 0, sizeof g_nc);
    g_nc_ready = 0; notes = 0;
}
static void wear(int n, uint32_t seed) {                       /* the game side's remember() */
    struct ncwho *w = &G->who[n];
    w->version++;
    w->count = 4;
    for (uint32_t i = 0; i < 12; i++) w->list[i / 3][i % 3] = seed + i;
    w->version++;
}
static void changes(void) { wear(0, 0x500); }
static void press(void) { G->who[1].undressed = 1; G->hold = 2; }
static void stops_half_way(void) { G->who[0].version++; G->who[0].list[0][0] = 0xBAD; }

static void reading(void) {
    static char whole[8192], part[8192];
    unlink(NC_FILE);
    memset(g_nc_disk, 0xAA, sizeof g_nc_disk);
    nc_read();
    assert(is_empty(0) && is_empty(1));                        /* missing */

    assert(!nc_write(sample) && !exists(NEW_FILE));
    nc_read();
    assert(is_sample(0) && is_sample(1));                      /* round trip, full list included */
    size_t n = get(whole, sizeof whole);

    static const char *const garbage[] = {
        "", "\n\n", "end\n", "Lucia 0 0 0\nJason 0 0 0\nend\n", "Jason", "Jason 3", "Jason x y z\n", "Jason 41 0 0\n", "Jason -1 0 0\n",
        "Jason 4294967295 0 0\n", "JasonJasonJasonJason 0 0 0\n", "Jason 1 0 0\nzz zz zz\nLucia 0 0 0\nend\n", "\xff\xfe\x01\x02\x03",
        "Jason 1 0 0\n1 2 3\nLucia 2 0 0\n1 2 3\nend\n", "Jason 1 2 0\n1 2 3\nLucia 0 0 0\nend\n",
        "Jason 0 1 0\nLucia 0 0 0\nend\n", "Jason 1 0 0\n1 2 3\nLucia 0 0 0\n",   /* undressed without a list; no end */
    };
    for (size_t i = 0; i < sizeof garbage / sizeof *garbage; i++) {
        read_text(garbage[i]);
        assert(is_empty(0) && is_empty(1));
    }
    put("\0\0\0\0Jason 0 0 0\n", 16); nc_read(); assert(is_empty(0) && is_empty(1));
    read_text("Jason 1 1 0\r\n1 2 3\r\nLucia 0 0 0\r\nend\r\n");
    assert(g_nc_disk[0].count == 1 && g_nc_disk[0].undressed && g_nc_disk[0].list[0][2] == 3 && is_empty(1));

    memset(part, 'A', sizeof part);                            /* oversized: one endless word, more pieces than the count allows */
    put(part, sizeof part); nc_read(); assert(is_empty(0) && is_empty(1));
    FILE *f = fopen(NC_FILE, "w");
    assert(f);
    fprintf(f, "Jason 40 0 0\n");
    for (int i = 0; i < 100000; i++) fprintf(f, "1 2 3\n");
    fclose(f);
    nc_read();
    assert(is_empty(0) && is_empty(1));

    for (size_t cut = 0; cut < n - 1; cut++) {                 /* cut off anywhere: nothing of it is taken */
        put(whole, cut);
        nc_read();
        assert(is_empty(0) && is_empty(1));
    }
}

static void writing(void) {
    static char before[8192], after[8192];
    struct rlimit old, small;
    unlink(NC_FILE);
    assert(!nc_write(sample));
    size_t n = get(before, sizeof before);
    struct ncwho other[2];
    memcpy(other, sample, sizeof other);
    other[0].list[0][0] ^= 1;

    signal(SIGXFSZ, SIG_IGN);                                  /* the disk is full half way */
    assert(!getrlimit(RLIMIT_FSIZE, &old));
    small = old; small.rlim_cur = n / 2;
    assert(!setrlimit(RLIMIT_FSIZE, &small));
    int r = nc_write(other);
    assert(!setrlimit(RLIMIT_FSIZE, &old));
    assert(r == -1 && !exists(NEW_FILE) && get(after, sizeof after) == n && !memcmp(before, after, n));

    FILE *f = fopen(NEW_FILE, "w");                            /* the payload died half way: the old file counts */
    assert(f && fwrite(before, 1, n / 2, f) == n / 2 && !fclose(f));
    nc_read();
    assert(is_sample(0) && is_sample(1));
    assert(!nc_write(other) && !exists(NEW_FILE));
    nc_read();
    assert(nc_same(&g_nc_disk[0], &other[0]) && is_sample(1));

    assert(!unlink(NC_FILE) && !mkdir(NC_FILE, 0755));         /* cannot be renamed into place */
    assert(nc_write(sample) == -1 && !exists(NEW_FILE));
    assert(!rmdir(NC_FILE) && !mkdir(NEW_FILE, 0755));         /* cannot be opened */
    assert(nc_write(sample) == -1 && !exists(NC_FILE));
    assert(!rmdir(NEW_FILE));
}

static void ticking(void) {
    unlink(NC_FILE);
    row = 0; new_game(); wear(0, 0x100);                       /* row off, or its state unknown: no file, no write to the game */
    unsigned char was[sizeof mem];
    memcpy(was, mem, sizeof mem);
    nc_tick(); row = -1; nc_tick(); row = 1; g_own = 0; nc_tick(); g_own = 1;
    assert(!exists(NC_FILE) && !exists(NEW_FILE) && !memcmp(was, mem, sizeof mem) && !g_nc_ready);

    new_game();                                                /* the first game ever: nothing known, nothing written */
    nc_tick();
    assert(G->loaded == 1 && !G->who[0].count && !exists(NC_FILE));
    wear(0, 0x100);
    assert(G->who[0].stored != G->who[0].version);
    nc_tick();
    assert(G->who[0].stored == G->who[0].version && exists(NC_FILE));

    assert(!nc_write(sample)); new_game();                     /* a restart gives the lists back, before the game side starts */
    game_down = 1; nc_tick(); game_down = 0;
    assert(!G->loaded);
    nc_tick();
    assert(G->loaded == 1 && nc_same(&G->who[0], &sample[0]) && nc_same(&G->who[1], &sample[1]));
    for (int n = 0; n < 2; n++) assert(G->who[n].stored == G->who[n].version && G->who[n].undressed == sample[n].undressed && G->who[n].left == sample[n].left);

    wear(0, 0x200); wear(1, 0x300);                            /* a payload restart keeps what the running game knows */
    memset(&g_nc, 0, sizeof g_nc); g_nc_ready = 0;
    nc_tick(); nc_read();
    assert(nc_same(&G->who[0], &g_nc_disk[0]) && nc_same(&G->who[1], &g_nc_disk[1]) && G->who[0].list[0][0] == 0x200);

    wear(0, 0x400); between_reads = changes;                   /* changes while it is read: not stored before the next second */
    nc_tick(); nc_read();
    assert(G->who[0].stored != G->who[0].version && g_nc_disk[0].list[0][0] == 0x200);
    nc_tick(); nc_read();
    assert(G->who[0].stored == G->who[0].version && g_nc_disk[0].list[0][0] == 0x500);
    stops_half_way(); nc_tick(); nc_read();
    assert(G->who[0].stored != G->who[0].version && g_nc_disk[0].list[0][0] == 0x500);
    G->who[0].version++;
    nc_tick();
    assert(G->who[0].stored == G->who[0].version);

    G->who[0].undressed = 1; G->who[0].left = 1;               /* undressed is stored without a new list */
    nc_tick(); nc_read();
    assert(g_nc_disk[0].undressed == 1 && g_nc_disk[0].left == 1);

    wear(1, 0x600); assert(!mkdir(NEW_FILE, 0755));            /* cannot be stored: never acknowledged, told when the press gives up */
    notes = 0;
    nc_tick(); nc_tick();
    assert(G->who[1].stored != G->who[1].version && !notes);
    G->off_failed++; nc_tick(); nc_tick();
    assert(notes == 1 && strstr(last_note, "could not be stored"));
    assert(!rmdir(NEW_FILE));
    nc_tick(); nc_read();
    assert(G->who[1].stored == G->who[1].version && g_nc_disk[1].list[0][0] == 0x600 && notes == 1);
    G->off_failed++; nc_tick(); nc_tick();                     /* every other failed press: once, in plain words */
    assert(notes == 2 && strstr(last_note, "Try again"));
    G->on_failed++; nc_tick(); nc_tick();
    assert(notes == 3 && strstr(last_note, "wardrobe"));
    G->empty++; nc_tick(); nc_tick();
    assert(notes == 4 && strstr(last_note, "too many"));

    /* row off: Jason is undressed in this game. It waits until he is dressed, then goes off by itself */
    assert(!nc_write(sample)); new_game(); nc_tick();
    G->hold = 1;
    assert(ncr_set(0) == -2 && row == 1 && strstr(last_note, "Jason") && !strstr(last_note, "Lucia"));
    nc_tick(); nc_tick();
    assert(row == 1 && G->closing == 1);
    assert(ncr_set(0) == -2 && row == 1 && strstr(last_note, "stays on"));   /* a second try takes it back */
    nc_tick();
    assert(row == 1 && !G->closing);
    assert(ncr_set(0) == -2); nc_tick();
    g_nc_closing = 0; g_nc_ready = 0; nc_tick();               /* the payload restarts meanwhile */
    assert(row == 1 && G->closing == 1 && g_nc_closing == 1);
    G->who[0].undressed = 0; G->hold = 0; G->doing = 3; nc_tick();   /* not while a change is under way */
    assert(row == 1);
    G->doing = 0; nc_tick();
    assert(row == 0 && !stored && !g_cfg[0] && !g_on[0] && !G->closing && !g_nc_closing && strstr(last_note, "off"));
    nc_read();
    assert(!g_nc_disk[0].undressed && g_nc_disk[0].count == 3);   /* S1: the file knows it too */

    /* S1: undressed in the file only (GTA closed, now Lucia is played), or in a ped that is gone: the row does not wait */
    row = 1; assert(!nc_write(sample)); new_game(); nc_tick();
    assert(G->who[0].undressed && ncr_set(0) == 0 && row == 0);
    row = 1; new_game(); nc_tick(); G->hold = 1;
    assert(ncr_set(0) == -2); nc_tick();
    G->hold = 0; nc_tick();
    assert(row == 0);
    row = 1; new_game(); nc_tick(); G->who[0].undressed = 0;   /* dressed in the last second: stored before the row goes off */
    assert(ncr_set(0) == 0 && row == 0); nc_read();
    assert(!g_nc_disk[0].undressed);
    row = 1; before_off = press;                               /* a press just before the sites go back: on again, and it waits */
    assert(ncr_set(0) == -2 && row == 1 && g_nc_closing == 1 && strstr(last_note, "Lucia"));
    G->hold = 0; G->who[1].undressed = 0; nc_tick();
    assert(row == 1);                                          /* N2: not before the game side knows that it is closing */
    nc_tick();
    assert(row == 0);
}

int main(void) {
    fill();
    writing();
    ticking();
    reading();
    puts("clothes.txt: round trip, garbage, oversized, cut off, failed writes, torn lists, row off");
    return 0;
}
#endif
