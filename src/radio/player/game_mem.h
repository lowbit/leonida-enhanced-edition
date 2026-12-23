/* The game's memory and life as the player sees them. */
#ifndef LEONIDA_GAME_MEM_H
#define LEONIDA_GAME_MEM_H
#include <string.h>
#include <ps5/kernel.h>
#include "phys_mem.h"
#include "proc_list.h"

/* The page table is looked up for every call: that of a game that has closed is never walked. */
static int game_mem(int pid, uint64_t va, void *buf, size_t len, int wr) {
    return pid > 0 && (g_cr3 = proc_cr3(pid)) ? phys_rw(va, buf, len, wr) : -1;
}
static int is_game(const struct kinfo_proc *ki, void *pid) { return ki->ki_pid == *(int *)pid && !strncmp(ki->ki_comm, "eboot.bin", 9); }
static int game_alive(int pid) { return proc_each(is_game, &pid) != 0; }   /* no list: taken for alive, looked at again */
#endif
