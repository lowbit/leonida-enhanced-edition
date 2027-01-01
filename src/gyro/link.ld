/* payload gyro */
GSTATE = 0xE800900;   /* payload own memory block (OWN_RVA 0xE800000, vipatch.c) */
RADIO  = RADIO_OBJECT;
FCST   = FC_S;
BACK   = 0xE826000;   /* asm/stick_aim.asm, which goes back to OL_BACK */
GPDIR  = GY_DIRECTOR;
VT_TP  = GY_VT_TP;
VT_FP  = GY_VT_FP;
ENTRY(gyro_entry)
SECTIONS {
  /* Payload reservations in the build's caves.map */
  . = 0xE800000;
  .text : { stub.o(.text) *(.text) }
  ASSERT(. <= 0xE800600, "gyro text too big (0xE800600 = .text2)")
  . = 0xE800600;
  .text2 : { *(.text2) }
  ASSERT(. <= 0xE800800, "gyro text2 too big (0xE800800 = constants)")
  . = 0xE800800;
  .rodata : { *(.rodata*) *(.data*) *(.bss*) *(COMMON) }
  ASSERT(. <= 0xE800900, "gyro constants too big (0xE800900 = GSTATE)")
  /DISCARD/ : { *(.eh_frame*) *(.comment) *(.note*) }
}
