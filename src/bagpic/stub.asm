; Uncensored, the Coke Baggie's picture: the ways into the game (bagpic.c tells what they are for).
BITS 64
extern work, DRAW_FIRST, SORT, WRAP, S
global draw_entry, request_entry, wrap_entry
%define REQ     S+0x00
%define MARKED  S+0x08
%define IMAGE   S+0x10
%define UI      S+0x20
%define TEXTURE S+0x28
%define RUNS    S+0x30
%define ASKED   S+0x34
%define HANDED  S+0x38
%define REFUSED S+0x3C
MARK equ 0x1000                     ; ../bagpic.h BP_MARK
section .text
; instead of the first call in the draw function of a UI picture: rdi, rsi, rdx = its arguments, still wanted.
draw_entry:
    inc dword [rel RUNS]
    test dword [rel REQ], 1         ; 1 or 3: something is to be made
    jz DRAW_FIRST
    push rdi
    push rsi
    push rdx
    call work
    pop rdx
    pop rsi
    pop rdi
    jmp DRAW_FIRST
; instead of the call that sorts the keys of a request to load files: rdi, rsi = first and end of the request's own copy of them, rdx = how many.
; Every request goes through here. The marked key becomes the real one, so the game's loading never sees it.
request_entry:
    mov rax, [rel MARKED]
    test rax, rax
    jz .sort
    mov rcx, rdi
.next:
    cmp rcx, rsi
    jae .sort
    cmp [rcx], rax
    jne .other
    xor qword [rcx], MARK
    lock inc dword [rel ASKED]
.other:
    add rcx, 8
    jmp .next
.sort:
    jmp SORT
; instead of the call that wraps a texture for the UI: rsi = the texture, r9 = the key it was asked by. Ours only while our
; image still holds it and somebody but the image does too (its count at +0x46), as the radio's picture. Else none: an empty tile.
wrap_entry:
    mov rax, [rel MARKED]
    test rax, rax
    jz .game
    cmp rax, r9
    jne .game
    xor esi, esi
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
