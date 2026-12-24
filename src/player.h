/* The radio player's process (vi-radio.elf, radio/player/): the one program Leonida starts. player.c keeps the rule:
   it is started on the home screen only, never between a launch of GTA VI and its end. */
#ifndef LEONIDA_PLAYER_H
#define LEONIDA_PLAYER_H
#include <stdint.h>
#include <sys/types.h>

/* The answer to "hello" is "leonida-player <PLAYER_PROTO> <PLAYER_ID> <idle|game>". PLAYER_ID (Makefile) is a hash of its
   sources and of the build image. A player with the same protocol can be used in a running game; on the home screen one with another
   id is replaced. */
#define PLAYER_HELLO "leonida-player"
#define PLAYER_PROTO 1
#define PLAYER_NAME  "leonida-radio"         /* its name in the console's list of processes */
#define PLAYER_CTL_PORT  9112                /* 127.0.0.1, UDP: commands */
#define PLAYER_LOCK_PORT 9118                /* 127.0.0.1, UDP: held by the one player that runs */

#pragma GCC visibility push(hidden)
/* No GTA VI runs: player_home_begin once, then player_home again and again. It never waits. 1 = nothing left to do,
   2 = the same, and it has just told the player of the game to wait for the radio.
   busy: something else of ours is under way, so nothing is loaded now.
   first: the caller itself says when all is ready, else player_home says when the player is there again. after_game: GTA VI has just
   closed. */
void player_home_begin(int first, int after_game);
int player_home(int busy);
/* In a game. player_attach: PLAYER_NONE, or who plays; never starts anything. */
enum { PLAYER_NONE, PLAYER_OURS, PLAYER_OTHER };
int player_attach(pid_t pid, uint64_t state, uint64_t song, uint64_t clock);
int player_gone(void);                       /* call once a second: 1 = the player this game had has ended */
void player_cmd(const char *cmd);
#pragma GCC visibility pop
#endif
