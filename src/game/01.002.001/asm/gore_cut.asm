; Dismemberment row, 01.002.001: as src/asm/gore_cut.asm, but here no register holds the hit at the site (0x50F36DA,
; jbe 0x50F385B): it is at [rbp-0x150] (read there at 0x50F35EC and 0x50F364A for the same +0x78). rax carries the
; random number and is kept; pop leaves the flags alone.
BITS 64
ORG 0xE812000
%define DM_CH 0xE812040
    push rax
    mov rax, [rbp-0x150]
    cmp dword [rax+0x78], 0
    pop rax
    je .game
    vmaxss xmm0, xmm0, [rel $$ + (DM_CH - 0xE812000)]
.game:
    vucomiss xmm0, xmm1
    jbe $$ + (DM_NOT_CUT - 0xE812000)
    jmp $$ + (DM_CUT - 0xE812000)
