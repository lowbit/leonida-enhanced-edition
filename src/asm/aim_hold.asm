; Better Aim: nothing holds the view of first person while the stick turns it (vipatch.c stick_aim.h).
; The game can hang an effect on that camera that keeps the view on the spot it pointed at when the effect began: seen close to a cop, with the
; sights up. Every turn of the stick was then thrown away, and the view stood still for up to a second. The stick is ours and centred for the
; game (asm/stick_aim.asm). Once a frame, before it uses them, the game asks each of these effects if it goes on.
; In the frames the stick turned this camera it is not asked but taken off, with the game's own AH_OFF(part, effect), which also clears the spot.
; What the game does here with an effect that says no only takes it off the list: with a spot left, or FIRST set (the effect is new, its spot is
; still to be worked out), the code behind it reads the last entry of a list without one, and the game crashes. AH_OFF leaves FIRST, so it goes here.
; Site AH_SITE `mov rax, [r14]; mov rdi, r14`, 6 B -> jmp here. rbx = the camera's part, r14 = the effect. Behind it the game calls the effect, so
; rax, rcx and the flags are free. AH_SITE + 6 = ask it, AH_SITE + 0x19 = the next one.
; nasm -f bin -o aim_hold.bin aim_hold.asm
BITS 64
%define CAVE   0xE827280
%define S      0xE826700          ; struct sa_box, stick_aim.h
%define ON     0x00
%define INVERT 0x14               ; + 4 = keep the turn
%define CAMERA 0x50
%define KIND   0xB8               ; 2 and 3: on foot, L2, weapon up, a camera we know, and the stick moved
%define LETGO  0xF4               ; u32 effects taken off
%define PART   0x33B0             ; where the first person camera has the part with these effects
%define LIST   0x70               ; in the part: the effects, and behind them what is worked out of them
%define FIRST  0x220              ; in the part: u8, 1 = a new effect
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        lea     rax, [R(S)]
        cmp     dword [rax + ON], 1
        jne     .game
        test    byte [rax + INVERT], 4
        jz      .game
        mov     ecx, [rax + KIND]
        sub     ecx, 2
        cmp     ecx, 1
        ja      .game
        mov     rcx, [rax + CAMERA]
        add     rcx, PART
        cmp     rcx, rbx
        jne     .game
        inc     dword [rax + LETGO]
        lea     rdi, [rbx + LIST]
        mov     rsi, r14
        call    $$ + (AH_OFF - CAVE)
        and     byte [rbx + FIRST], 0xFE
        jmp     $$ + (AH_SITE + 0x19 - CAVE)
.game:  mov     rax, [r14]
        mov     rdi, r14
        jmp     $$ + (AH_SITE + 6 - CAVE)
