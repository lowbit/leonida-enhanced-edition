; No criminal profile, second store: script native nat_4FA3A918D3A62600 (RVA 0x6BC8AF0) SETs the profile score
; [entry+0x144] from the script's float argument. Site 0x6BC8B1A..0x6BC8B27 (13 B, both moved here):
;   vmovss xmm0,[rbx+8] / vmovss [rax+0x144],xmm0  ->  jmp 0x8ECAB60 + 8 nops.
; The native is non-leaf (push rbp/rbx/rax frame, calls crit_section_lock before and tail-jumps to
; crit_section_unlock after), so pushing the zero below rsp is safe. xmm0 and flags are dead after the site.
; Execute-only text: the zero comes from the stack, never from the cave area. max(NaN, 0) = 0.
BITS 64
ORG NCP_SET_CAVE
    vmovss xmm0, [rbx+8]
    push 0
    vmaxss xmm0, xmm0, [rsp]
    lea rsp, [rsp+8]
    vmovss [rax+0x144], xmm0
    jmp NCP_SET_BACK
