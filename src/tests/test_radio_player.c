/* The radio player as one process for several games (radio/player/vi_radio.c), against a stand-in for the game's memory, the
   decoders and the messages: it does nothing without a game, looks for the songs again at every attach, writes nothing before the
   payload's mark and the ring are there and nothing after a detach or a closed game, and each game begins as with a new player. */
#define _GNU_SOURCE
#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include "radio/game_data.h"

/* ---- time, the game's memory */
static double T = 1000;
#define STATE 0x10000u
#define SONG  0x20000u
#define CLOCK 0x30000u
#define RING  0x100000u
struct game { int pid, up; uint8_t state[0x80], song[RADIO_SONG_SIZE], ring[0xC00 + 65536 * 4]; uint32_t clock; } g_now;
static int writes, reads, listens;                            /* listens: the station is tuned, the cave takes music */
static void word(int at, uint32_t v) { memcpy(g_now.state + at, &v, 4); }
static uint32_t get(int at) { uint32_t v; memcpy(&v, g_now.state + at, 4); return v; }
static void ring_on(void) { uint64_t r = RING; memcpy(g_now.state + 8, &r, 8); }
#define LEONIDA_GAME_MEM_H
static int game_alive(int pid) { return g_now.up && pid == g_now.pid; }
static int game_mem(int pid, uint64_t va, void *buf, size_t n, int wr) {
    assert(pid == g_now.pid);                                 /* never another process */
    if (!g_now.up) return -1;
    uint8_t *m = va >= RING && va + n <= RING + sizeof g_now.ring ? g_now.ring + (va - RING) :
                 va >= CLOCK && va + n <= CLOCK + 4 ? (uint8_t *)&g_now.clock + (va - CLOCK) :
                 va >= SONG && va + n <= SONG + sizeof g_now.song ? g_now.song + (va - SONG) :
                 va >= STATE && va + n <= STATE + sizeof g_now.state ? g_now.state + (va - STATE) : NULL;
    assert(m);
    if (wr) { assert(get(0x2C) == 0x44415249u && get(8)); writes++; memcpy(m, buf, n); } else { reads++; memcpy(buf, m, n); }
    return 0;
}
static double carry;
static void run_for(double s) {                               /* the cave plays 48,000 frames a second */
    T += s; g_now.clock += (uint32_t)(s * 1000 + 0.5);
    if (!g_now.up || !listens || !get(8)) return;
    carry += s * 48000; uint32_t have = get(0x10) - get(0x14), n = (uint32_t)carry < have ? (uint32_t)carry : have;
    word(0x14, get(0x14) + n); carry -= (uint32_t)carry;
}

/* ---- the messages: a script of "at this time, this happens" */
struct step { double wait; const char *cmd; void (*then)(void); };
static const struct step *script; static double due;
static char replies[8][96]; static int nreplies, timeouts;
static ssize_t f_recvfrom(int s, void *b, size_t n, int fl, struct sockaddr *a, socklen_t *al) {
    (void)s; (void)a; (void)al;
    double end = T + 10;
    while (T < due) { if (fl & MSG_DONTWAIT) return -1; if (due > end) { T = end; timeouts++; return -1; } T = due; }
    const struct step *now = script++;
    due = T + script->wait;
    if (now->then) now->then();
    if (!now->cmd) return fl & MSG_DONTWAIT ? -1 : f_recvfrom(s, b, n, fl, a, al);
    size_t k = strlen(now->cmd); assert(k <= n); memcpy(b, now->cmd, k);
    return (ssize_t)k;
}
static ssize_t f_sendto(int s, const void *b, size_t n, int fl, const struct sockaddr *a, socklen_t al) {
    (void)s; (void)fl; (void)a; (void)al; snprintf(replies[nreplies++ % 8], 96, "%.*s", (int)n, (const char *)b); return (ssize_t)n;
}
static int binds;
static int f_socket(int d, int t, int p) { (void)d; (void)t; (void)p; return 700; }
static int f_bind(int s, const struct sockaddr *a, socklen_t n) { (void)s; (void)a; (void)n; binds++; return 0; }
static int f_close(int s) { assert(s == 700); return 0; }
static int f_sso(int s, int l, int o, const void *v, socklen_t n) { (void)s; (void)l; (void)o; (void)v; (void)n; return 0; }
static int f_usleep(double us) { run_for(us / 1e6); return 0; }
static int f_clock(int c, struct timespec *t) { (void)c; t->tv_sec = (time_t)T; t->tv_nsec = (long)((T - (double)(time_t)T) * 1e9); return 0; }

/* ---- the decoders: "120.wav" is 120 s of a steady tone */
struct vr_dec { long at, len; };
static int open_files;
#define PLAYER_ID "abc"
#define DIR_ "radio-test"                                      /* in a folder of this run */
#define syscall(...) (void)0
#pragma GCC diagnostic ignored "-Wformat-truncation"   /* gcc does not know that a cut path is looked for in vain */
#define SYS_thr_set_name 0
#define recvfrom f_recvfrom
#define sendto f_sendto
#define socket f_socket
#define bind f_bind
#define close f_close
#define setsockopt f_sso
#define usleep f_usleep
#define clock_gettime f_clock
#define main player_main
#include "radio/player/vi_radio.c"
#undef main
#undef close
int vr_is_audio(const char *p) { const char *d = strrchr(p, '.'); return d && !strcmp(d, ".wav"); }
vr_dec *vr_open(const char *p, unsigned *rate, unsigned *ch) {
    if (atol(strrchr(p, '/') + 1) <= 0) return NULL;   /* "0.wav": cannot be read */
    vr_dec *d = calloc(1, sizeof *d); assert(d); open_files++; *rate = 48000; *ch = 2; d->len = atol(strrchr(p, '/') + 1) * 48000L; return d;
}
long vr_read(vr_dec *d, int16_t *b, long n) { if (n > d->len - d->at) n = d->len - d->at; for (long i = 0; i < 2 * n; i++) b[i] = i & 2 ? 3000 : -3000; d->at += n; return n; }
void vr_close(vr_dec *d) { open_files--; free(d); }
unsigned long long vr_length(vr_dec *d) { return (unsigned long long)d->len; }
int vr_seek(vr_dec *d, unsigned long long f) { d->at = (long)f; return 0; }

/* ---- the days */
static void put(const char *name, const char *text) { char p[256]; snprintf(p, sizeof p, DIR_ "/%s", name); FILE *f = fopen(p, "w"); assert(f); fputs(text, f); fclose(f); }
static void new_game(int pid) { memset(&g_now, 0, sizeof g_now); g_now.pid = pid; g_now.up = 1; writes = reads = 0; listens = 0; }
static void first(void) { assert(!strcmp(replies[0], "leonida-player 1 abc idle") && !g_nt && !reads && !writes); new_game(41); }
static void attached(void) {
    assert(!strcmp(replies[1], "attached 5") && nreplies == 2);
    assert(g_nt == 4 && g_nf == 2 && g_paused && !writes);                       /* no mark, no ring: nothing written */
    char b[128] = ""; FILE *f = fopen(DIR_ "/folders.txt", "r"); assert(f && fgets(b, sizeof b, f) && !strcmp(b, "2\n")); fclose(f);
}
static void no_ring(void) { assert(!writes && !g_ri_ring); word(0x2C, 0x44415249u); word(0x40, 7); ring_on(); listens = 1; }
static uint32_t heard_from;
static void plays(void) {
    float gain; memcpy(&gain, g_now.state + 0x20, 4);
    assert(get(0x10) - get(0x14) > 48000 / 10 && fabsf(gain * 32768 - 0.4f) < 0.001f);
    assert(!strncmp((char *)g_now.song, "Custom~n~", 9) && g_ri_flush == 7);     /* counts on from what the game has */
    assert(get(0x14) > 48000 * 5); heard_from = get(0x14);
}
static void folder1(void) { assert(!strncmp((char *)g_now.song, "Rock~n~", 7) && get(0x40) == 8); listens = 0; }
static void away(void) { assert(!strcmp(replies[(nreplies - 1) % 8], "attached 5") && nreplies == 3); listens = 1; }   /* the repeated attach: only answered */
static int w0;
static void jumped(void) { assert(get(0x40) >= 9); }
static void leaves(void) { w0 = writes; }
static void quiet(void) { assert(!g_nt && !open_files && writes == w0 && !g_game.pid); }
static void still(void) { quiet(); assert(timeouts > 20 && binds > 40); new_game(42); put("60.wav", ""); }   /* the ports are opened again in the silence */
static void second(void) { assert(g_nt == 5 && g_paused && !g_ri_ring && !g_ri_flush && g_lim == 1 && !writes); word(0x2C, 0x44415249u); ring_on(); listens = 1; }
static void crash(void) { assert(writes > 100); g_now.up = 0; }
static void crashed(void) { w0 = writes; quiet(); assert(!strcmp(replies[(nreplies - 1) % 8], "leonida-player 1 abc idle")); new_game(43); }
static void straight(void) { assert(g_nt == 5 && g_game.pid == 43); word(0x2C, 0x44415249u); ring_on(); listens = 1; }
static void next_one(void) { assert(writes > 100); new_game(44); }                                             /* attach without a detach before it */
static void third(void) { assert(g_game.pid == 44 && g_paused && !writes); for (int i = 0; i < 5; i++) { char p[64]; static const char *const n[] = { "100.wav", "110.wav", "60.wav", "Rock/70.wav", "Rock/80.wav" }; snprintf(p, sizeof p, DIR_ "/%s", n[i]); remove(p); } }
static void none(void) { assert(!g_nt && !writes && !open_files); new_game(45); }
static void last(void) { assert(!g_nt && !writes && !g_game.pid); put("0.wav", ""); }
static void unreadable(void) { assert(g_nt == 1 && g_game.pid == 45); word(0x2C, 0x44415249u); ring_on(); listens = 1; }
static void left(void) { assert(!g_nt && !g_game.pid); remove(DIR_ "/0.wav"); put("90.wav", ""); }
static void ends(void) { assert(g_nt == 1); }
#define A(n, pid) "attach " #n " " #pid " 10000 20000 30000"
static const struct step day[] = {
    { 95, "hello", NULL }, { 1, NULL, first }, { 1, A(5, 41), NULL }, { 1, NULL, attached }, { 0, "next", NULL }, { 0, "vol 40", NULL }, { 5, "resume", NULL }, { 5, NULL, no_ring },
    { 6, NULL, plays }, { 0, "folder 1", NULL }, { 1, NULL, folder1 }, { 0, A(5, 41), NULL }, { 20, NULL, away }, { 1, NULL, jumped }, { 0, "detach", leaves },
    { 1, NULL, quiet }, { 250, NULL, still }, { 0, A(6, 42), NULL }, { 1, NULL, second }, { 0, "resume", NULL }, { 30, NULL, crash }, { 4, "hello", NULL }, { 0.1, NULL, crashed },
    { 0, A(7, 43), NULL }, { 1, NULL, straight }, { 0, "resume", NULL }, { 30, A(8, 44), next_one }, { 1, NULL, third }, { 0, "detach", NULL },
    { 1, NULL, none }, { 0, A(9, 45), NULL }, { 1, NULL, last }, { 0, A(10, 45), NULL }, { 1, NULL, unreadable }, { 0, "resume", NULL }, { 5, "detach", NULL },
    { 1, NULL, left }, { 0, A(11, 45), NULL }, { 1, NULL, ends }, { 0, "stop", NULL }, { 1e9, NULL, NULL } };

int main(void) {
    char here[] = "/tmp/radio-player.XXXXXX", cmd[64];
    if (!mkdtemp(here) || chdir(here)) return 1;
    mkdir(DIR_, 0777); mkdir(DIR_ "/Rock", 0777);
    put("100.wav", ""); put("110.wav", ""); put("Rock/70.wav", ""); put("Rock/80.wav", ""); put("radio.txt", "shuffle=1\nvolume=40\n");
    script = day; due = T + day[0].wait;
    assert(!player_main() && script == day + sizeof day / sizeof *day - 1 && !open_files && !g_nt);
    snprintf(cmd, sizeof cmd, "rm -rf %s", here);
    if (system(cmd)) return 1;
    puts("five games with one player");
    return 0;
}
