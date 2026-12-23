; Uncensored, the Coke Baggie: the way into baggie.c. The other site is a call of the game that goes to tick instead.
BITS 64
extern drain, DRAIN_BACK
global drain_entry
section .text
; vmovss [rbp-0x2c], xmm0 (5 B) near the start of the stamina function: xmm0 = points, rdi = the ped's stamina, esi = its third
; argument, all still live; the stack is 16-byte aligned.
drain_entry:
    push rdi
    push rsi
    call drain
    pop rsi
    pop rdi
    vmovss [rbp-0x2c], xmm0
    jmp DRAIN_BACK
%if BAGGIE_ACTION
extern started
global start_entry
; instead of the lock call in the native that starts an item's action: rdi = the lock, r15 = how the script called it.
start_entry:
    mov rsi, r15
    jmp started
%endif
