; VI-Patch Custom = Radio Off: one-word request writer on the game's main thread (2026-12-01).
; Site 0x8386FF6 `mov rdi,[rip+..]` (7 bytes, orig 48 8b 3d d3 a3 bf 05, RDIP 0xDF813D0) in the pad manager update,
; back to 0x8386FFD. Cave 0x8ECB700.
; radiocustom (mode "auto") puts the player's vehicle radio emitter in REQP and the request in REQV; the cave writes
; [REQP + 0x200] = REQV once (emitter radio request: 1 = on, 2 = off; the radio update 0x1184D4C turns it into
; emitter +0x3D7) and clears REQP. The payload never writes game heap itself. No calls.
BITS 64
%ifndef CAVE
%define CAVE OFF_CAVE_AT
%endif
ORG CAVE
%define B(a) [rel $$ + ((a) - CAVE)]
%define REQP OFF_REQP             ; u64 emitter (0 = nothing to do)
%define REQV OFF_REQV             ; u32 value for emitter +0x200
%define DONE OFF_DONE             ; u32 requests written
%define CNT  OFF_COUNT            ; u32 frames (alive check)
%define NEXT OFF_NEXT
%define RDIP OFF_RDIP

entry:
    push rax
    push rcx
    inc dword B(CNT)
    mov rax, B(REQP)
    test rax, rax
    jz .go
    mov ecx, B(REQV)
    mov [rax + 0x200], ecx
    mov qword B(REQP), 0
    inc dword B(DONE)
.go:
    pop rcx
    pop rax
    mov rdi, B(RDIP)
    jmp NEXT
