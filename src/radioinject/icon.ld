IC      = RI_IC;
IN      = 0xE802CA0;
FACTORY = RI_IMAGE_CREATE;
GETTEX  = RI_IMAGE_TEXTURE;
ENTRY(icon_hook)
SECTIONS {
  /* See the build's caves.map for the icon reservation. */
  . = RI_ICONHOOK;
  .text : { *(.text.0hook) *(.text*) }
  ASSERT(. <= RI_ICONHOOK_END, "icon hook too big")
  . = RADIO_STATE + 0x80;
  .rodata : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.rodata) == 0, "no constants in memory")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
