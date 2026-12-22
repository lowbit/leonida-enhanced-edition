/* No clothing (undress.c) */
lock = GAME_LOCK;             unlock = GAME_UNLOCK;
outfit_of = NC_OUTFIT_OF;      request_new = NC_REQUEST_NEW;   request_free = NC_REQUEST_FREE;
capture = NC_CAPTURE;       item_add = NC_ITEM_ADD;      item_remove = NC_ITEM_REMOVE;
capture_item = NC_CAPTURE_ITEM;  commit = NC_COMMIT;        slot_has = NC_SLOT_HAS;
dress = NC_DRESS;         dress_copy = NC_DRESS_COPY;    drop_request = NC_DROP_REQUEST;
handle_copy = NC_HANDLE_COPY;    nothing = NC_NOTHING;
PLAYER = RADIO_PED;        PEDS = NC_PEDS;          UI_FLAGS = UI_TIME_FLAGS;
OUTFIT_LOCK = NC_OUTFIT_LOCK;   REQ_COUNT = NC_REQ_COUNT;     REQS = NC_REQS;
CATEGORIES = NC_CATEGORIES;    CATEGORY_COUNT = NC_CATEGORY_COUNT;
RECORDS = NC_RECORDS;       RECORD_COUNT = NC_RECORD_COUNT;
ITEMS = NC_ITEMS;         item_of = NC_ITEM_OF;
PAD_BACK = NC_PAD_BACK;      DRESS_GO = NC_DRESS_GO;      DRESS_NOT = NC_DRESS_NOT;
S = 0xE813000;
ENTRY(pad_entry)
SECTIONS {
  /* Payload reservations in the build's caves.map */
  . = 0xE814000;
  .text : { stub.o(.text) *(.text*) }
  ASSERT(. <= 0xE816000, "undress code too big for its range in caves.map")
  .rodata : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.rodata) == 0, "undress: constants would not be in the patch")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
