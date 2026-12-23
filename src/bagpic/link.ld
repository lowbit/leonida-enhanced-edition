/* Uncensored, the Coke Baggie's picture (bagpic.c) */
file_of = BP_FILE_OF;        SIZES = BP_SIZES;             VALUE_VT = BP_VALUE_VT;     DRAW_FIRST = BP_DRAW_FIRST;
make_image = RI_IMAGE_CREATE;  make_texture = RI_IMAGE_TEXTURE;
MEASURE_BACK = BP_MEASURE_BACK;
GUARD = BP_GUARD;            WRAP = BP_WRAP;               UI_FLAGS = UI_TIME_FLAGS;
S = 0xE81A000;
ENTRY(draw_entry)
SECTIONS {
  /* Payload reservations in the build's caves.map */
  . = 0xE819000;
  .text : { stub.o(.text) *(.text*) *(.rodata*) }
  ASSERT(. <= 0xE81A000, "the picture's code is too big for its range in caves.map")
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "bagpic: data would not be in the patch")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
