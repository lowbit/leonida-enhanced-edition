; No clothing: the two jumps into undress.c. Each hook replaces one whole game instruction; the other three
; sites are calls of the game that go to tick and script_capture instead.
BITS 64
extern pad, tick, guard, PAD_BACK, DRESS_GO, DRESS_NOT
global pad_entry, guard_entry
section .text
; 0x8386FDF cmp byte [rdi+0x45c], 0 (7 B) in the pad manager update: rdi = pad 1, after the Freecam hook and before
; 0x889DB0 turns the held bits into button events. rdi stays live, the stack is 16-byte aligned.
pad_entry:
    push rdi
    push rdi
    call pad
    pop rdi
    pop rdi
    cmp byte [rdi+0x45c], 0
    jmp PAD_BACK
; 0x5B2F359 je 0x5B2F40B (6 B) in the function that dresses a ped: rbx = ped, r14 = request, flags from the game.
guard_entry:
    je DRESS_NOT
    mov rdi, rbx
    mov rsi, r14
    call guard
    test eax, eax
    jne DRESS_NOT
    jmp DRESS_GO
