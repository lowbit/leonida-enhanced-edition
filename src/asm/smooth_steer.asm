; Smooth steering (payload only, own memory block 0xE803700). Port of Diner0l's GTA6-Car-Smooth-Control 1.0 (MIT,
; third_party/smooth-control/LICENSE): same code, with RIP-relative addresses and its state moved into the own block.
;
; Hook 0x838A8F9 (CPad::Update, 5 B: vmovlps [rbx+0x38], xmm8, the left stick store after the game's radial dead zone)
; -> here. The cave does that store, then for pad 0 only, while the player sits in a vehicle, curves the stick's X:
;     x -> x * (a + (1 - a) * x * x)      a = linear share (state +0, 0 = the default 0.4)
; Full lock stays 1.0; small movements around the centre get finer. On foot and for other pads nothing changes.
; Hot-wiring and the game's other stick games keep the plain stick: they want the stick at the rim (length 0.9375) in a
; random direction, and the curve pulls every slanted direction inside that. Each runs under a kind (1 to 10) and keeps
; its state at component 0x47 +0x790 + 4 * kind: 1 or 2 while it runs, 3 to 5 once it is over (0x5EE8D30, 0x5EE8A50).
; Vehicle check, plain reads: player ped [PED] -> ped component 0x47 (stride [POOL], table [POOL+0xC], comps
; [POOL+0x1C]) -> flags +0x10: bit 5 -> vehicle [c+0x8A8], bit 11 -> [c+0x8F8]; entity type byte +0x30 & 0xFE == 2.
; State (16 B, zero when the own block is made): +0 float a (0 = 0.4), +4 u32 off (non-zero: no curve),
; +8 u32 frames curved (for tests), +12 unused. The payload writes +0 for the chosen strength (vipatch.c), never +4.
; Registers: flags, rax, rcx, rdx, rsi and ymm14/15 are saved and restored; only pad +0x38 and the state change.
BITS 64
DEFAULT REL
%define CAVE  0xE803700
%define STATE 0xE803880
ORG CAVE

%define PED   PLAYER_PED          ; player ped pointer
%define POOL  ENTITY_POOL         ; entity pool: stride, +0xC index table, +0x1C component array
%define BACK  SS_BACK             ; the instruction after the hooked store
%define R(x)  ($$ + ((x) - CAVE))      ; an RVA as a RIP-relative operand (ORG is the cave's RVA)

    vmovlps [rbx+0x38], xmm8
    pushfq
    push rax
    push rcx
    push rdx
    push rsi
    lea rax, [R(PAD0)]
    cmp rbx, rax
    jne .done
    lea rsi, [R(STATE)]
    cmp dword [rsi+4], 0
    jne .done
    mov rax, [R(PED)]
    test rax, rax
    jz .done
    mov ecx, [rax+0x9c]
    mov edx, ecx
    and edx, 0x3E0000
    cmp edx, 0x60000
    jne .done
    and ecx, 0x1FFFF
    lea rdx, [R(POOL)]
    imul ecx, [rdx]
    add ecx, 0x47
    mov rax, [rdx+0xC]
    test rax, rax
    jz .done
    movzx ecx, word [rax+rcx*2]
    cmp ecx, 0xFFFF
    je .done
    mov rdx, [rdx+0x1C]
    test rdx, rdx
    jz .done
    imul rcx, [rdx+0x478]
    add rcx, [rdx+0x470]
    test rcx, rcx
    jz .done
    mov eax, 10
.stick_game:
    mov edx, [rcx+rax*4+0x790]
    dec edx
    cmp edx, 2
    jb .done
    dec eax
    jnz .stick_game
    mov edx, [rcx+0x10]
    mov rax, [rcx+0x8a8]
    test dl, 0x20
    jnz .gotveh
    mov rax, [rcx+0x8f8]
    bt edx, 11
    jnc .done
.gotveh:
    test rax, rax
    jz .done
    mov dl, [rax+0x30]
    and dl, 0xFE
    cmp dl, 2
    jne .done
    sub rsp, 64
    vmovdqu [rsp], ymm14
    vmovdqu [rsp+32], ymm15
    mov eax, [rsi]
    test eax, eax
    jnz .have_a
    mov eax, 0x3ECCCCCD                ; 0.4f
.have_a:
    lea rcx, [rbx+0x38]
    call curve
    inc dword [rsi+8]
    vmovdqu ymm14, [rsp]
    vmovdqu ymm15, [rsp+32]
    add rsp, 64
.done:
    pop rsi
    pop rdx
    pop rcx
    pop rax
    popfq
    jmp BACK
curve:                                  ; [rcx] = x * (a + (1 - a) * x * x), a in eax
    vmovd xmm15, eax
    mov eax, 0x3F800000
    vmovd xmm14, eax
    vsubss xmm14, xmm14, xmm15
    vmulss xmm14, xmm14, [rcx]
    vmulss xmm14, xmm14, [rcx]
    vaddss xmm14, xmm14, xmm15
    vmulss xmm14, xmm14, [rcx]
    vmovss [rcx], xmm14
    ret
