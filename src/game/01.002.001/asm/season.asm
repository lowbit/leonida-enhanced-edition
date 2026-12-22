; Weather fix on 01.002.001: the story's season (season.h, the payload's side). The game's scripts pick the season only on
; an event; one they missed leaves a wrong season standing, and the save keeps it. Byte for byte the code of Leonida
; 1.2.0, which has it from VI-Patch ("Weather 3.3"); 1.2.0 ran it on this version.
; Site 0x151BF25 (`cmp dword [0xAFD2400], 0`, 7 B, in the per-frame weather update 0x151AF20) -> jmp here. It is reached
; only by the branch at 0x151AF5B, at the start of the function: no register holds anything yet and rsp is aligned. The
; way back is the instruction behind it, a `je` that needs the flags of the compare, or our own hook there (gWR).
;   Nothing is done while a script holds the weather (frozen, a blend, a pin) or no story flag is set.
;   The first flag found, latest chapter first, names the season. Another one than last time: the game's own season switch
;   (set, cycle), which also ends a day offset; up to 8 frames until the cycle reads back.
;   The same one: for 600 frames the switch again if the game goes back to the cycle that was there before, and that is
;   one of the story's. After that the season is the game's, until the flags change or the payload clears KEY.
; nasm -f bin -o season.bin season.asm
BITS 64
%define CAVE    0x8F6A400
%define KEY     SE_KEY            ; u8 low byte of the story's cycle (0 = look again), u8 tries * 0x20, u16 frames left
%define BEFORE  SE_KEY+4          ; u32 the cycle that was there
org CAVE
%define R(a) rel $$ + ((a) - CAVE)
%define T(a) $$ + (a) - CAVE

        cmp     byte [R(WR_CUR+0x40)], 0        ; frozen
        jne     .out
        cmp     dword [R(WR_BLEND)], -1
        jne     .out
        cmp     dword [R(WF_PINNED)], 0
        jge     .out
        mov     ecx, [R(WF_FLAGS)]
        test    ecx, ecx
        je      .out
        mov     r8, [R(WF_FLAGS+8)]
        test    r8, r8
        je      .out
        lea     r10d, [rcx-1]
        jmp     .story
.out:   cmp     dword [R(SE_CMP)], 0            ; the game's instruction
        jmp     T(SE_BACK)

.story: mov     edi, 0x98175b29                 ; flag, set, cycle: the table in weather.h
        mov     esi, 0x6c51f409
        mov     edx, 0xb0f34e0c
        call    .flag
        jne     .found
        mov     edi, 0x47b03a5c
        mov     esi, 0x91f6d955
        mov     edx, 0xe402eeea
        call    .flag
        jne     .found
        mov     edi, 0x35c1167e
        mov     esi, 0x6a4fdbc9
        mov     edx, 0x6f9d6d8a
        call    .flag
        jne     .found
        mov     edi, 0x63f7f2eb
        mov     esi, 0x6a4fdbc9
        mov     edx, 0x011cfbc6
        call    .flag
        jne     .found
        mov     edi, 0x01612dbb
        mov     esi, 0x3eac282a
        mov     edx, 0xd74c17e3
        call    .flag
        jne     .found
        mov     byte [R(KEY)], 0
        jmp     .out

.found: cmp     dl, [R(KEY)]
        jne     .work
        cmp     word [R(KEY+2)], 0
        je      .out
.work:  push    rbx
        push    r12
        push    r13
        mov     ebx, esi
        mov     r12d, edx
        lea     r13, [R(KEY)]
        call    .active
        jb      .done
        cmp     r12b, [r13]
        jne     .new
        dec     word [r13+2]
        cmp     edx, r12d
        je      .done
        cmp     edx, [r13+4]
        jne     .done
        mov     eax, edx
        cmp     eax, 0xd74c17e3
        je      .again
        cmp     eax, 0x011cfbc6
        je      .again
        cmp     eax, 0x6f9d6d8a
        je      .again
        cmp     eax, 0xe402eeea
        je      .again
        cmp     eax, 0xb0f34e0c
        jne     .done
.again: shr     word [r13+2], 2
        call    .switch
.done:  pop     r13
        pop     r12
        pop     rbx
        jmp     .out
.new:   mov     [r13+4], edx
        cmp     edx, r12d
        je      .set
        call    .switch
        call    .active
        jb      .try
        cmp     edx, r12d
        jne     .try
.set:   movzx   eax, r12b
        or      eax, 600 << 16
        jmp     .key
.try:   add     byte [r13+1], 0x20
        jae     .done
        movzx   eax, r12b                       ; 8 tries: left to the game
.key:   mov     [r13], eax
        jmp     .done

.switch:                                        ; the game's season switch (set, cycle) under the script lock
        lea     rdi, [R(WR_SCRIPTCS)]
        call    T(GAME_LOCK)
        mov     edi, ebx
        mov     esi, r12d
        call    T(SE_SWITCH)
        lea     rdi, [R(WR_SCRIPTCS)]
        call    T(GAME_UNLOCK)
        ret
.active:                                        ; edx = the active cycle's name; carry: no season table
        mov     eax, [R(WF_ACTIVE)]
        movzx   ecx, word [R(WF_SETS+8)]
        cmp     eax, ecx
        jae     .none
        mov     rcx, [R(WF_SETS)]
        test    rcx, rcx
        je      .none
        lea     rax, [rax+rax*2]
        lea     rcx, [rcx+rax*8]
        mov     eax, [R(WF_ACTIVE+4)]
        movzx   edx, word [rcx+0x10]
        cmp     eax, edx
        jae     .none
        mov     rcx, [rcx+8]
        lea     rax, [rax+rax*4]
        mov     edx, [rcx+rax*8]
        clc
        ret
.none:  stc
        ret
.flag:  mov     r11d, edi                       ; ne: the flag edi is set
        and     r11d, r10d
.probe: lea     eax, [r11+r11*2]
        mov     eax, [r8+rax*4]
        test    eax, eax
        je      .absent
        cmp     eax, edi
        je      .there
        inc     r11d
        and     r11d, r10d
        jmp     .probe
.absent: xor    eax, eax
        ret
.there: test    eax, eax
        ret
