/* Uncensored, the Coke Baggie (baggie.c) */
lock = GAME_LOCK;      unlock = GAME_UNLOCK;
PLAYER = PLAYER_PED;   TIMER = BG_TIMER;   EVENT_CHECK = BG_EVENT_CHECK;
S = 0xE817000;
ENTRY(asked)
SECTIONS {
  /* Payload reservations in the build's caves.map */
  . = 0xE816000;
  .text : { stub.o(.text) *(.text*) *(.rodata*) }
  ASSERT(. <= 0xE817000, "the baggie's code is too big for its range in caves.map")
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "baggie: data would not be in the patch")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
