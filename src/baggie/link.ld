/* Uncensored, the Coke Baggie (baggie.c) */
lock = GAME_LOCK;            unlock = GAME_UNLOCK;
factor_of = BG_FACTOR_OF;    stamina_of = BG_STAMINA_OF;   health_of = BG_HEALTH_OF;   bag_of = BG_BAG_OF;
stamina_add = BG_STAMINA_ADD;  item_count = BG_ITEM_COUNT;   handle_of = BG_HANDLE_OF;
set_health = BG_SET_HEALTH;  show_bar = BG_SHOW_BAR;       BAR_ON = BG_BAR_ON;          entity_of = BG_ENTITY_OF;
PLAYER = PLAYER_PED;         UI_FLAGS = UI_TIME_FLAGS;     TIMER = BG_TIMER;
DATABASE = BG_DATABASE;      start_action = BG_START_ACTION;  held_item = BG_HELD_ITEM;
can_start = BG_CAN_START;    stop_action = BG_STOP_ACTION; on_foot = BG_ON_FOOT;
DRAIN_BACK = BG_DRAIN_BACK;
S = 0xE817000;
ENTRY(drain_entry)
SECTIONS {
  /* Payload reservations in the build's caves.map */
  . = 0xE816000;
  .text : { stub.o(.text) *(.text*) *(.rodata*) }
  ASSERT(. <= 0xE817000, "the baggie's code is too big for its range in caves.map")
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "baggie: data would not be in the patch")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
