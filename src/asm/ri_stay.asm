; Custom stays on the vehicle radio (own block 0xE802480, 50 B). Replaces slot 0x20 of the vehicle radio emitter's
; vtable (RVA 0xA2AD0B0, original 0x189CA20 "must this emitter leave its station?"), which the vehicle radio update
; 0x1183D30 asks every frame while it plays. The original says leave when the station is locked, hidden (player's
; vehicle) or its +0x64C is 0.0; the game zeroes Custom's +0x64C whenever the hidden station's own controller stops.
; For Custom's station (bss RI_BLANK_ST 0xE6E2E78, 0 = none) a "leave" becomes "stay" and is counted (u32 0xE8024B8).
; Every other station gets the original answer.
BITS 64
%define CAVE 0xE802480
ORG CAVE
    push rbp
    mov rbp, rsp
    push rbx
    push rax                                    ; rsp 16-byte aligned for the call
    mov rbx, rsi
    call RI_STAY_ORIG
    test al, al
    jz .out
    mov rcx, [rel $$ + (RI_BLANK_ST - CAVE)]
    test rcx, rcx
    jz .out
    cmp rbx, rcx
    jne .out
    inc dword [rel $$ + (0xE8024B8 - CAVE)]
    xor eax, eax
.out:
    add rsp, 8
    pop rbx
    pop rbp
    ret
