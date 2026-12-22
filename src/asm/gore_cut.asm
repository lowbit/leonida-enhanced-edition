; Dismemberment row (own block): chance that a bullet takes a limb or the head off = max(the game's, DM_CH). From VI-Patch
; 1.9.5's gore_dm_own.asm. Site 0x4FD01E0, `jbe 0x4FD036F` (6 B) after `vucomiss xmm0, xmm1`: xmm0 = chance, xmm1 = 0,
; eax = the random number (kept), r14 = the hit. Only hits by a weapon ([r14+0x78] != 0) are raised: bleeding and falls
; keep the game's chance (0), or downed people would lose the head while bleeding (VI-Patch issue #186).
; DM_CH (float 0..1) is written by dm_tick.
BITS 64
ORG 0xE812000
%define DM_CH 0xE812040
    cmp dword [r14+0x78], 0
    je .game
    vmaxss xmm0, xmm0, [rel $$ + (DM_CH - 0xE812000)]
.game:
    vucomiss xmm0, xmm1
    jbe $$ + (DM_NOT_CUT - 0xE812000)
    jmp $$ + (DM_CUT - 0xE812000)
