; Uncensored, the Coke Baggie's picture: the ways into bagpic.c. rdi = the element in the first two.
BITS 64
extern look, DRAW_FIRST, GUARD, MEASURE_BACK, WRAP, S
global draw_entry, measure_entry, wrap_entry
%define INSTEAD S+0x18
%define IMAGE   S+0x20
%define UI      S+0x30
%define TEXTURE S+0x38
%define HANDED  S+0x40
%define REFUSED S+0x44
section .text
%macro LOOK 0                       ; rdi, rsi, rdx: the function's arguments, still wanted
    push rdi
    push rsi
    push rdx
    call look
    pop rdx
    pop rsi
    pop rdi
%endmacro
; instead of a call at the start of the element's draw function.
draw_entry:
    LOOK
    jmp DRAW_FIRST
; instead of mov rax, [GUARD] (7 B) at the start of its measure function, a jump:
; no thread can stand between it and the next instruction.
measure_entry:
    sub rsp, 8
    LOOK
    add rsp, 8
    mov rax, [rel GUARD]
    jmp MEASURE_BACK
; instead of the call that wraps a texture for the UI: rsi = the texture, r9 = the key it was asked by. Ours only while our
; image still holds it and somebody but the image does too (its count at +0x46), as the radio's picture.
wrap_entry:
    mov rax, [rel INSTEAD]
    test rax, rax
    jz .game
    cmp rax, r9
    jne .game
    mov rax, [rel IMAGE]
    test rax, rax
    jz .gone
    mov rax, [rax+0x10]
    test rax, rax
    jz .gone
    cmp rax, [rel UI]
    jne .gone
    mov rax, [rel TEXTURE]
    test rax, rax
    jz .gone
    cmp word [rax+0x46], 2
    jb .gone
    mov rsi, rax
    lock inc dword [rel HANDED]
    jmp WRAP
.gone:
    lock inc dword [rel REFUSED]
.game:
    jmp WRAP
