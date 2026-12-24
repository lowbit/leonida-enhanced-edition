; Uncensored, the Coke Baggie: the ways into baggie.c, but for the one that goes straight to a C function.
BITS 64
section .text
extern asked, event, EVENT_CHECK
global ask_entry, event_entry
; instead of the lock call in the natives that are asked for an item's action and that start it: rdi = the lock, r15 = how the script called it.
ask_entry:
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
