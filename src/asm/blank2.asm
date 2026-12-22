; "no song line" cave v2 (own block 0xE802400): the game's current-track getter 0xF9C0B0 answers NULL (no track) for
; Custom (station ptr at bss RI_BLANK_ST 0xE6E2E78) AND, while the live label hop runs, for the hop station (own 0xE802438,
; 0 = none). Everything else chains to the notrack cave 0xE802170 (Custom radio group). All 19 callers handle NULL.
BITS 64
%define CAVE 0xE802400
ORG CAVE
    mov rax, [rel $$ + (RI_BLANK_ST - CAVE)]
    cmp rdi, rax
    je .none
    mov rax, [rel $$ + (0xE802438 - CAVE)]
    test rax, rax
    jz .chain
    cmp rdi, rax
    jne .chain
.none:
    xor eax, eax
    ret
.chain:
    jmp 0xE802170
