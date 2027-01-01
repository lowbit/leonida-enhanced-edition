; Photo Studio free camera: Photo Studio opened in a cutscene gets the camera that goes round the character, and all its controls.
; The game looks once, as Photo Studio opens, at the camera it was opened on. Is that none of the player's own (a cutscene, the shots after
; loading), it takes a camera that stands still and tells the script that the camera takes no input. Here such a camera counts as one of the
; player's: 0x10 in the flags, 0x20 to 0x80 (the other kinds) away, and no script's wish for a camera that stands still. The game's own
; code makes the camera; it needs the player and the director's camera for that, so without one of them nothing changes.
; Site PS_SITE `movzx ecx, word [rbx + 0x424]`, 7 B -> jmp here. rbx = the photo director, r14 = Photo Studio's state, eax = how many scripts
; want it to stand still, edx = 0x400 a camera that moves / 0. rsi and the flags are free.
; nasm -f bin -o photo_scene.bin photo_scene.asm
BITS 64
%define CAVE   0xE828300
%define FLAGS  0x424
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        movzx   ecx, word [rbx + FLAGS]
        test    cl, 0x10
        jnz     .back
        test    edx, edx
        jnz     .back
        test    r14b, 0x20
        jz      .back
        cmp     qword [R(PA_WHO_ELSE)], 0
        je      .back
        mov     rsi, [R(PS_DIRECTOR)]
        test    rsi, rsi
        jz      .back
        cmp     qword [rsi + 0x910], 0
        je      .back
        and     ecx, 0xFF1F
        or      ecx, 0x10
        mov     edx, 0x400
        xor     eax, eax
.back:  jmp     $$ + (PS_SITE + 7 - CAVE)
