; Run Anywhere row (vipatch.c run_anywhere.h): the player moves as outdoors where the game allows only a walk.
; Every area can give the people in it a movement profile, a name that stands under KEY in their blackboard. Shops, homes, lobbies and some
; other areas have slow ones: another speed curve and no run. Without a name, or without a blackboard, the game takes its "default".
; Four functions read the name: the speed curve (RA_CURVE), the profile itself (RA_NAME), its own record (RA_RECORD) and the limits
; of the mover (RA_MOVER). Each first asks RA_BOARD for the blackboard. Sites: those four calls -> call here, which makes the call itself and
; answers "none" for the player while his area has one of the names in LIST. Any other name stays the game's, the one of a robbery too, and
; so does a top speed that a script sets for a mission: that is another value (SET_PED_MAX_MOVE_BLEND_RATIO).
; edi = the number of the person, rax = the answer, all as in RA_BOARD. Nothing is written in the game.
; The names and that they make the walk: Kerosene by ACDevkit, Sprint Indoors by Daniel210191 (MIT), written anew.
; nasm -f bin -o run_anywhere.bin run_anywhere.asm
BITS 64
%define CAVE   0xE827000
%define S      0xE827100          ; struct ra_box, run_anywhere.h; zero when the own block is made
%define HELD   S + 0              ; u32 how often a name was held back
%define LAST   S + 4              ; u32 the last one of them
%define KEY    0xEACEA4DE
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)

        mov     rax, [R(PLAYER_PED)]
        test    rax, rax
        jz      .game
        cmp     [rax + 0x9C], edi
        jne     .game
        sub     rsp, 0x18
        call    $$ + (RA_BOARD - CAVE)
        mov     [rsp + 8], rax
        test    rax, rax
        jz      .out
        lea     rdi, [rax + 0x40]
        mov     esi, KEY
        lea     rdx, [rsp]
        mov     dword [rdx], 0
        call    $$ + (RA_READ - CAVE)
        test    al, al
        jz      .out
        mov     eax, [rsp]
        lea     rcx, [rel LIST]
        mov     edx, (END - LIST) / 4
.next:  cmp     [rcx + 4 * rdx - 4], eax
        je      .held
        dec     edx
        jnz     .next
.out:   mov     rax, [rsp + 8]
        add     rsp, 0x18
        ret
.held:  inc     dword [R(HELD)]
        mov     [R(LAST)], eax
        xor     eax, eax
        add     rsp, 0x18
        ret
.game:  jmp     $$ + (RA_BOARD - CAVE)

LIST:   dd      0xDBE4BF79, 0xE2906FC5, 0x216993EA, 0xE9091537, 0x7748019A   ; joaat: shop, apartment, interior, indoors, restrictedarea
        dd      0x823AAD82                                                   ; name not known: a hotel's pool deck and its rooms
END:
