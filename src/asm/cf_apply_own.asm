; Color filter (payload, own block, issue #206): our preset is applied by the game's per-frame override slot check,
; at our strength, whatever the game does to the slot. Site 0x973266 (cmp byte [0xD6B808C], 1) -> jmp here; the game's
; je 0x973DB5 after it stays in place and is never reached through the hook (both exits below go past it).
; The game turns the slot on at 1.0 without touching the index and off again when
; cutscene scenes change: our preset flashed at full strength, then went missing, until the payload's next tick.
; CF_OWN_IDX (our preset's index while we apply it, else -1) and CF_OWN_STR are written by cf_tick.
BITS 64
ORG 0xE801100
%define CF_OWN_IDX 0xE8011F0
%define CF_OWN_STR 0xE8011F4
%define OV_IDX     CF_OV_IDX
%define OV_ON      CF_OV_ON
%define MODS_PTR   CF_MODS_PTR
%define MODS_N     CF_MODS_N
%define R(a) [rel $$ + ((a) - 0xE801100)]
    mov eax, R(CF_OWN_IDX)
    test eax, eax
    js .game                      ; no preset of ours: the game's own path
    cmp byte R(OV_ON), 1
    jne .ours                     ; slot off: ours anyway
    cmp eax, R(OV_IDX)
    jne .game                     ; the game's own modifier in the slot: it goes first (cf_tick steps aside)
.ours:
    movzx ecx, word R(MODS_N)
    cmp eax, ecx
    jae .after
    mov rcx, R(MODS_PTR)
    mov rdi, [rcx + rax*8]        ; eax >= 0: upper half of rax is 0
    test rdi, rdi
    jz .after
    vmovss xmm0, R(CF_OWN_STR)
    mov esi, -1
    call CF_PUSH                ; as the game's slot path (0x973DDE): push {modifier, strength}
.after:
    cmp byte R(OV_ON), 1
    je CF_SLOT_ON                   ; slot on: its embedded modifier at the slot strength, as the game does
    jmp CF_AFTER
.game:
    cmp byte R(OV_ON), 1
    je CF_SLOT_OFF
    jmp CF_AFTER
