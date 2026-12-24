; Uncensored, our pictures for items: the ways into the game (bagpic.c tells what they are for).
BITS 64
extern work, DRAW_FIRST, SORT, WRAP, S
global draw_entry, request_entry, wrap_entry
%define REQ     S+0x00
%define REAL    S+0x08
%define RUNS    S+0x18
%define SHOWN   S+0x40              ; 0x40 for each item:
IMAGE   equ 0x00
UI      equ 0x08
TEXTURE equ 0x10
ASKED   equ 0x18
HANDED  equ 0x1C
REFUSED equ 0x20
MARKS equ 0x7000                    ; ../bagpic.h BP_MARK: 0x1000, 0x2000, 0x4000 = item 0, 1, 2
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
; Every request goes through here. A marked key becomes the real one, so the game's loading never sees it.
request_entry:
    mov rax, [rel REAL]
    test rax, rax
    jz .sort
    mov rcx, rdi
.next:
    cmp rcx, rsi
    jae .sort
    mov r8, [rcx]
    xor r8, rax                     ; what differs from the real key: 0 = it is that one
    jz .other
    test r8, ~MARKS
    jnz .other
    mov [rcx], rax
    shr r8d, 13                     ; the mark -> the item
    shl r8d, 6
    lea r9, [rel SHOWN]
    lock inc dword [r9+r8+ASKED]
.other:
    add rcx, 8
    jmp .next
.sort:
    jmp SORT
; instead of the call that wraps a texture for the UI: rsi = the texture, r9 = the key it was asked by. Ours only while our
; image still holds it and somebody but the image does too (its count at +0x46), as the radio's picture. Else none: an empty tile.
wrap_entry:
    mov rax, [rel REAL]
    test rax, rax
    jz .game
    xor rax, r9
    jz .game                        ; the cigarettes
    test rax, ~MARKS
    jnz .game
    shr eax, 13
    shl eax, 6
    lea r10, [rel SHOWN]
    add r10, rax
    xor esi, esi
    mov rax, [r10+IMAGE]
    test rax, rax
    jz .gone
    mov rax, [rax+0x10]
    test rax, rax
    jz .gone
    cmp rax, [r10+UI]
    jne .gone
    mov rax, [r10+TEXTURE]
    test rax, rax
    jz .gone
    cmp word [rax+0x46], 2
    jb .gone
    mov rsi, rax
    lock inc dword [r10+HANDED]
    jmp WRAP
.gone:
    lock inc dword [r10+REFUSED]
.game:
    jmp WRAP
