; Uncensored, the Coke Baggie: the ways into baggie.c, but for those that go straight to a C function.
BITS 64
section .text
%if BAGGIE_REAL
extern asked, event, EVENT_CHECK
global can_entry, start_entry, event_entry
; instead of the lock call in the natives that are asked for an item's action and that start it: rdi = the lock, r15 = how the script called it.
can_entry:
    xor edx, edx
    jmp ask
start_entry:
    mov edx, 1
ask:
    mov rsi, r15
    jmp asked
; the first call in the function that reports an item's use to the scripts: edi = the ped's number, r15 = the ped, r13d = what is reported, rbx = about what.
event_entry:
    push rdi
    mov rdi, r15
    mov esi, r13d
    mov rdx, rbx
    call event
    pop rdi
    jmp EVENT_CHECK
%else
extern drain, DRAIN_BACK, health_set
global drain_entry, health_entry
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
; instead of the lock call in the native that sets an entity's health: rdi = the lock, rbx = how the script called it.
health_entry:
    mov rsi, rbx
    jmp health_set
%endif
