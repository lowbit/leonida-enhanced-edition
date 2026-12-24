; Uncensored, the Manifesticks in the shops: what the game answers when somebody asks if they may be shown and bought.
;
; The game keeps a byte of flags for every item (4 = may be shown, 8 = may be bought). The two sticks have 0. The flags are left
; alone, because the save is written from them; only three questions are answered here instead: the two of the shops'
; scripts (natives 0x8A50F6947A775EB4 and 0xF79734D90E203BC7) and the one of the purchase itself. Their calls come here.
; Any other item, or a stick that is not sold now, goes straight on to the game's own function with nothing changed.
; rdi = the table, esi = the item, edx = the flag; the answer is al, so rax is free.
;
; PRICE (stickshop.h sp_state.price, 0 when the own block is made): u32 for Vitality, u32 for Pure, 0 = not sold.
BITS 64
DEFAULT REL
%define CAVE  0xE82C340
%define PRICE 0xE82C020
ORG CAVE
%define R(x) ($$ + ((x) - CAVE))       ; an RVA as a RIP-relative operand (ORG is the cave's RVA)
%macro ASK 1
    mov eax, [R(PRICE)]
    cmp esi, 0x06210773                ; Vitality
    je %%stick
    mov eax, [R(PRICE + 4)]
    cmp esi, 0x38586BE1                ; Pure
    jne %%game
%%stick:
    test eax, eax
    jz %%game
    mov eax, 1
    ret
%%game:
    jmp R(%1)
%endmacro
script_asks:
    ASK SP_ASK_SCRIPT
    align 16, int3
purchase_asks:
    ASK SP_ASK_BUY
