; No criminal profile (PROFILE.md): the profile score [entry+0x144] never goes below 0 -> always Professional (tier 7).
; Site 0x5D3353C (crime update 0x5D32E50 saves the new score: vmovss [rbx+0x144],xmm1, 8 B) -> here.
; 0 is the score of a new game, so saves stay normal. The other two stores of the score (script SET
; native, save restore) have their own caves: profile_clamp_set.asm, profile_clamp_load.asm.
; Game code pages are execute-only (ELF text p_flags = 1): a cave must never READ data from the text cave area.
; The zero lives on the stack (the crime updater is non-leaf: no red zone in use).
BITS 64
ORG NCP_CRIME_CAVE
    push 0
    vmaxss xmm1, xmm1, [rsp]
    lea rsp, [rsp+8]
    vmovss [rbx+0x144], xmm1
    jmp NCP_CRIME_BACK
; Separate site: GET level native 0x6BCCB60, 0x6BCCB8A `48638048010000` (movsxd rax,[rax+0x148]) -> `31c00f1f440000`
; (xor eax,eax; nop5). Level [entry+0x148] 1..3 = Psychopathic stages the menu shows instead of the score tier (script
; databinding: level 0 -> tier icon, 1/2/3 -> icons 5/6/7). LeonidaLoader / scripts raise it. Reads 0 -> menu uses the tier.
