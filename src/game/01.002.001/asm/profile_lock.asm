; No criminal profile, 01.002.001: as src/asm/profile_lock.asm, but here the crime update (0x5E29810) keeps the entry in
; r14. Site 0x5E29B10: vmovss [r14+0x144], xmm1, 9 B. xmm1 is written again before the next read, eax too.
BITS 64
ORG NCP_CRIME_CAVE
    push 0
    vmaxss xmm1, xmm1, [rsp]
    lea rsp, [rsp+8]
    vmovss [r14+0x144], xmm1
    jmp NCP_CRIME_BACK
