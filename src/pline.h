/* One line of a patch group and what the groups in game/<version>/data_*.h are written with. */
#ifndef LEONIDA_PLINE_H
#define LEONIDA_PLINE_H
#include <stdint.h>

struct pline { uint32_t rva; uint32_t n; const char *orig; const char *new_; };
/* A group this version of the game does not have (yet): empty lines, as many as code may name one by one. Its setting is
   left out (supported_setting in patches.h) and nothing of it is ever written: length 0. Never put a zero or another
   version's address in instead. The number of lines tells a left-out group from a real one (IN_SHAPE in patches.h), so
   no real group has as many (check_caves.py). */
#define NO_LINE { 0, 0, "", "" }
#define LEFT_OUT { NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE, NO_LINE }
#define IS_HERE(lines) ((lines)[0].n != 0)
/* the bytes of a 32-bit distance, and a 5-byte jump from one RVA to another */
#define REL32(next, to) (uint8_t)((to) - (next)), (uint8_t)(((to) - (next)) >> 8), (uint8_t)(((to) - (next)) >> 16), (uint8_t)(((to) - (next)) >> 24)
#define JMP5(site, to) 0xE9, REL32((site) + 5, to)
#endif
