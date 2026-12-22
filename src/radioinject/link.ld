RIST = RADIO_STATE;
AUDG = RI_AUDIO_GLOBALS;
OUTG = RI_MIXER_OUT;
GENF = RI_GENF;
RIBM = 0xE802C00;
RIOW = 0xE802C80;
ENTRY(ri_gen)
SECTIONS {
  /* the payload's own memory block (the build's caves.map zone "own") */
  . = 0xE802600;
  .text : { *(.text*) }
  ASSERT(. <= 0xE802C00, "radio inject cave too big (0xE802C00 = station bitmap RIBM)")
  . = RADIO_STATE + 0x80;
  .rodata : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.rodata) == 0, "no constants in memory: code pages are execute-only")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
