; Menu Music row, Radio (own memory block 0xE824000): the radio the player had on plays on in the pause menu and on the
; map. The game pauses two things a station needs there: its tracks (audio timer 2), and the sounds that carry it from
; its mixer channel to the speakers (timer 0, with the world's sounds). With these four hooks the tracks run on while
; the player's own radio plays, and of the sounds on timer 0 only the player's own station is not paused. The world,
; other cars' radios and the score (timer 3) stay paused, and with the radio off everything pauses as in the game.
; The station's sounds are not updated in the menu either: the menu's mix scene turns the radio's category down to
; silence, and an update would take that volume in. So they keep the voice and the volume they had when it opened, and
; a sound the game has paused already is heard again only after the menu (Radio picked in the open menu).
;
; HEARD: set to HOLD each time the radio update sees the player's emitter playing with a level above 0 (read before the
; menu fade), counted down once per audio update: 0 a few frames after the radio went off. The game's own state for this
; (radio +0xF90) cannot be used: it is 0 in the menu.
; MENU: 1 if the game's last timer 3 test saw a pause menu or the map open.
; SWEEP: set to HOLD when a sound leaves KEEP (the player's emitter changed), counted down once per audio update. A sound
; that was kept running is not on its first paused update any more, so the game would never pause it: while SWEEP runs,
; every paused sound gets its Pause again, which does nothing to a sound that has had it.
; PLAY: 1 if the player's own sounds are not to be paused.
; WAIT: audio updates left in which a pause counts as the menu's, set to LAG while the world runs or the menu is seen.
; The menu may be seen later than the pause, or not for a moment between two of its pages, and a sound paused in between
; would stay silent.
; KEEP: the player's own station sounds, 3 pointers. Only compared, never read through: a stale one is harmless.
; All are only written here (vipatch.c mm_set zeroes them before the hooks go in).
BITS 64
%define CAVE  0xE824000
%define HEARD 0xE824200
%define MENU  0xE824201
%define SWEEP 0xE824202
%define PLAY  0xE824203
%define WAIT  0xE824204
%define KEEP  0xE824208
%define HOLD  8
%define LAG   4
ORG CAVE
%define R(a) [rel $$ + ((a) - CAVE)]

; Radio update, 0x65B857E (9 B, vmulss xmm1, xmm0, [r15+0xFD4]): level of the player's playing emitter (rax) in xmm0,
; times the frontend fade. Not counted while a script has the flag FrontendRadioDisabled (counter 0xD66BBB8) set: the
; radio is then only a sound in the world. The volatile registers but xmm0 and xmm1 are free: the other way to
; 0x65B84E4 comes out of a call. The handle lookup 0x11C9340 (edi, esi -> rax or 0) changes only ecx, edx and esi.
    vmulss xmm1, xmm0, [r15 + 0xFD4]
    vmovd ecx, xmm0
    test ecx, ecx
    jle .silent                   ; 0 or negative
    cmp dword R(MR_RADIO_DISABLED), 0
    jg .silent
    lea r9, R(KEEP)
    lea r8, [rax + 0x340]         ; left and right together
    call .sound
    add r8, 0x30                  ; +0x370, +0x378: left and right of an emitter that plays without a place in the world
    call .sound
    add r8, 8
    call .sound
    mov byte R(HEARD), HOLD
.silent:
    jmp MR_LEVEL_BACK
.sound:                           ; the sound of the handle {u32 id, u16 slot} at r8 goes to the KEEP slot r9, r9 to the next
    mov edi, [r8]
    movzx esi, word [r8 + 4]
    call MR_BY_HANDLE
    xchg [r9], rax
    cmp [r9], rax
    je .same
    test rax, rax
    jz .same
    mov byte R(SWEEP), HOLD
.same:
    add r9, 8
    ret

; Timer 3 test 0x1899620, at 0x18998BF (7 B, cmp byte [0xE6B5E20], 0): only noted here, its answer stays the game's.
; bl bit 0: a pause menu is open, r11b: the map is. eax is free (al is loaded next), ecx is not.
    times 0x80 - ($ - $$) int3
    mov eax, ebx
    or eax, r11d
    and al, 1
    mov byte R(MENU), al
    cmp byte R(MR_PAUSE_MENU), 0
    jmp MR_TIMER3_BACK                 ; its jne takes these flags

; Audio update, 0x6596E50 (5 B, mov esi, 1): esi is the paused state timer 2 gets if one of the two pause bytes the
; menu can set is set. The game calls functions right before this, so the volatile registers are free and the stack is
; aligned. 0xE3A8A0 (a pause menu is open) is called by this function itself further down; the map comes from MENU.
    times 0xC0 - ($ - $$) int3
    cmp byte R(SWEEP), 0
    je .swept
    lock dec byte R(SWEEP)        ; the radio update may set it at the same moment
.swept:
    cmp byte R(HEARD), 0
    je .paused
    dec byte R(HEARD)
    mov al, R(MR_WORLD_PAUSED)          ; timer 0 and the two pause bytes: 0 if the world runs
    or al, R(MR_PAUSE_MENU)
    or al, R(MR_PAUSE_OTHER)
    jnz .menu
.seen:
    mov byte R(WAIT), LAG
    jmp .play
.menu:
    mov rax, R(MR_FRONTEND)
    cmp dword [rax], 2            ; photo mode is not the menu: paused as in the game
    je .paused
    call MR_MENU_OPEN
    or al, R(MENU)
    jnz .seen
    cmp byte R(WAIT), 0
    je .paused
    dec byte R(WAIT)
.play:
    mov byte R(PLAY), 1
    movzx esi, byte R(MR_PAUSE_ALWAYS)  ; what the game uses when neither byte is set: this one always pauses
    jmp MR_UPDATE_BACK
.paused:
    mov byte R(PLAY), 0
    mov esi, 1
    jmp MR_UPDATE_BACK

; Sound update 0x6CE020, at 0x6CE164 (5 B, movzx eax, byte [rdi+rcx+0x20]): the paused state of the timer of the sound
; r11, timer n at rdi + n * 0x20 + 8, rcx = n * 0x20. A paused sound is not updated, and on the first paused update the
; game calls its Pause, which stops its mixer source. The player's own sounds go on past that call as long as timer 2,
; their station's clock, runs. eax and the flags are free (both are set next, 0x6D0E2B is the way of a sound paused
; before), r14 is where the game sets it on its way to that call.
; Where data_radio.h has MR_SOUND_R12, the game stores r12 at [rbx + MR_SOUND_R12] right behind the hook and takes it from
; there again after that call: the ways out of here that do not go through that store need it done.
    times 0x150 - ($ - $$) int3
    movzx eax, byte [rdi + rcx + 0x20]
%ifdef MR_SOUND_R12
    mov [rbx + MR_SOUND_R12], r12
%endif
    test al, al
    jz .back
    cmp r11, R(KEEP)
    je .own
    cmp r11, R(KEEP + 8)
    je .own
    cmp r11, R(KEEP + 16)
    je .own
    cmp byte R(SWEEP), 0
    jne .stop
.back:
    jmp MR_SOUND_BACK
.own:
    cmp byte R(PLAY), 0
    je .stop
    cmp byte [rdi + 2 * 0x20 + 0x20], 0
    je MR_SOUND_WAS_PAUSED
.stop:                            ; the radio stopped or moved on with the menu open: this may not be the first paused
    lea r14, [rdi + rcx + 8]      ; update, and a second Pause does nothing
    jmp MR_SOUND_PAUSE
