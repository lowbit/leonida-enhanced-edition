; No clothing: Photo Studio keeps its whole camera. At its start the script gamemodes asks the native 96E960A6566F49B5 whether the
; player's clothes meet the condition 434FA23F, and when they do it limits the camera. Its call of the game's check comes here:
; rdi = ped, esi = condition, the answer is al. For the player the answer to this condition is no while somebody is undressed
; by our press. Any other question goes on to the game with nothing changed.
BITS 64
%define CAVE 0xE828000
%define HOLD 0xE81361C          ; undress.c struct state, hold
ORG CAVE
%define R(a) [rel $$ + ((a) - CAVE)]
    cmp esi, 0x434FA23F
    jne .game
    cmp rdi, R(PLAYER_PED)
    jne .game
    cmp dword R(HOLD), 0
    je .game
    xor eax, eax
    ret
.game:
    jmp $$ + (NP_CONDITION - CAVE)
