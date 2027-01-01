; Better Aim in the sights of first person (vipatch.c stick_aim.h): the view may turn on while the body has not followed yet.
; With the sights up the game keeps the view within 90 degrees of where the body points, and the body follows in steps, up to a second late. A stick
; that turns fast got there first, and the view stood still until the body had moved. In third person the game has no such limit.
; The game works the two limits out anew in every frame (ST_SITE is right behind it) and uses them further on in the same function. Here they
; become its own "no limit", half a circle each way, for the first person camera and in the frames asm/stick_aim.asm had the stick.
; Site ST_SITE `vmovsd xmm0, [r14 + 0x1C00]`, 9 B -> jmp here; the last lines do that load and go back behind it. r14 = the camera's look object.
; It is behind a call, so rax, rcx and the flags are free there. No other register changes.
; nasm -f bin -o sights_turn.bin sights_turn.asm
BITS 64
%define CAVE   0xE827200
%define S      0xE826700          ; struct sa_box, stick_aim.h
%define ON     0x00
%define CAMERA 0x50
%define KIND   0xB8               ; 1 to 3: on foot, L2, weapon up, and a camera we know
%define FREED  0xDC               ; u32 frames without the limit
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        lea     rax, [R(S)]
        cmp     dword [rax + ON], 1
        jne     .game
        mov     ecx, [rax + KIND]
        dec     ecx
        cmp     ecx, 2
        ja      .game
        mov     rcx, [rax + CAMERA]
        add     rcx, 0x1080                     ; the look object of the first person camera; the other one has it at 0x1250
        cmp     rcx, r14
        jne     .game
        mov     dword [r14 + 0x1BF0], 0xC0490FDB
        mov     dword [r14 + 0x1BF4], 0x40490FDB
        inc     dword [rax + FREED]
.game:  vmovsd  xmm0, [r14 + 0x1C00]
        jmp     $$ + (ST_SITE + 9 - CAVE)
