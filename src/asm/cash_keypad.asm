; Cash keypad (payload only, own memory block 0xE81C200): opens the game's own on-screen keyboard when the payload asks.
;
; The game's main loop calls its keyboard's update (0x244D250: is the dialog done, take its result, close it) once a
; frame at 0xD17775; that call comes here instead. 0x6E70140 opens the keyboard, as the update itself does when a text
; has to be typed again, so it runs on the same thread and from the same place as in the game. No arguments go in and the
; caller uses no result; the update runs every time. The addresses are 01.003.001's; in 01.002.001: update 0x2567FA0, its call
; 0xE8FEC5, opening 0x6F55D20.
;
; State (at 0xE81C300, zero when the own block is made):
;   +0x00 u32 request number (payload)    +0x04 u32 last number answered (here)
;   +0x08 u32 answer: the keyboard's state after the call, 0 = open, 3 = the system refused it; 0x100 = the game has one open
;   +0x10 what 0x6E70140 takes (payload): u32 type, u32 language, u64 title, u64 0, u64 first text, u32 length, u32 pad index
;   +0x40 u16 title[64] (payload)
BITS 64
DEFAULT REL
%define CAVE   0xE81C200
%define STATE  0xE81C300
%define UPDATE CA_KP_UPDATE
%define OPEN   CA_KP_OPEN
%define KB_STATE CA_KB_STATE      ; 0 open, 1 done, 2 cancelled, 3 failed, -1 none yet
%define KB_OPEN  CA_KP_KB_OPEN    ; u8, 1 from the dialog's start until the update has closed it
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))       ; an RVA as a RIP-relative operand (ORG is the cave's RVA)

    mov eax, [R(STATE)]
    cmp eax, [R(STATE+4)]
    je .update
    push rax                            ; rsp = 0 mod 16 for the call
    mov ecx, 0x100
    cmp dword [R(KB_STATE)], 0
    je .answer
    cmp byte [R(KB_OPEN)], 0
    jne .answer
    lea rdi, [R(STATE+0x10)]
    call R(OPEN)
    mov ecx, [R(KB_STATE)]
.answer:
    pop rax
    mov [R(STATE+8)], ecx
    mov [R(STATE+4)], eax
.update:
    jmp R(UPDATE)
