/* needs: gNP */
/* No clothing in Photo Studio: the real call and cave (the bytes in game/<version>/). Only the player's answer to the one condition
   changes, and only while somebody is undressed. x86-64 only. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "patches.h"
#pragma GCC diagnostic pop
#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif
#define HOLD 0xE81361Cu
static uint8_t *game; static uint64_t asked_ped; static uint32_t asked;
static int check(uint64_t ped, uint32_t condition) { asked_ped = ped; asked = condition; return 1; }   /* the game: yes to all */
static void line(const struct pline *l, const char *hex) { for (uint32_t i = 0; i < l->n; i++) { unsigned v; assert(sscanf(hex + 2 * i, "%2x", &v) == 1); game[l->rva + i] = (uint8_t)v; } }

int main(void) {
    game = mmap(0, 0xF000000, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); assert(game != MAP_FAILED);
    int (*to)(uint64_t, uint32_t) = check; uint64_t player = 0x7f1200001000, other = player + 0x10; uint32_t site = gNP[1].rva;
    memcpy(game + NP_CONDITION, "\x48\xb8", 2); memcpy(game + NP_CONDITION + 2, &to, 8); memcpy(game + NP_CONDITION + 10, "\xff\xe0", 2);
    memcpy(game + site - 4, "\x48\x83\xec\x08", 4); memcpy(game + site + 5, "\x48\x83\xc4\x08\xc3", 5);      /* the call, in a function of its own */
    memcpy(game + PLAYER_PED, &player, 8);
    int (*native)(uint64_t, uint32_t); void *at = game + site - 4; memcpy(&native, &at, 8);
    for (int on = 0; on < 2; on++) {
        line(&gNP[0], gNP[0].new_); line(&gNP[1], on ? gNP[1].new_ : gNP[1].orig);
        for (uint32_t hold = 0; hold < 4; hold++) {
            memcpy(game + HOLD, &hold, 4);
            for (int who = 0; who < 2; who++) for (int c = 0; c < 2; c++) {
                uint64_t ped = who ? other : player; uint32_t condition = c ? 0x9D84E0AFu : 0x434FA23Fu; asked = 0;
                int ours = on && hold && !who && !c;
                assert((native(ped, condition) & 0xFF) == !ours);
                assert(ours ? !asked : asked == condition && asked_ped == ped);
            }
        }
    }
    puts("Photo Studio's question about the clothes: ok");
    return 0;
}
