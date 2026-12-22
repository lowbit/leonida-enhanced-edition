; No criminal profile, third store: save restore 0x64CA910 writes each entry's saved score to [entry+0x144].
; Site 0x64CAA63 (vmovss [rax+0x144],xmm0, 8 B) -> jmp 0x8ECAB80 + 3 nops. An old save with a negative score
; loads as 0 (Professional) instead of keeping its low profile until the next crime.
; The function is non-leaf (sub rsp,0x18 frame, calls in the loop), so pushing the zero below rsp is safe. xmm0 is
; reloaded or clobbered by a call before any further read, flags are set again by test r14,r14 at 0x64CAA78.
BITS 64
ORG NCP_LOAD_CAVE
    push 0
    vmaxss xmm0, xmm0, [rsp]
    lea rsp, [rsp+8]
    vmovss [rax+0x144], xmm0
    jmp NCP_LOAD_BACK
