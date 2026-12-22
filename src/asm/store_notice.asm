; Offline Store notice (payload only, own memory block). Offline the pause menu's Store page can never load: it shows
; empty tiles for 10 s, then the game's "No Network Connection (Error: 0x50150001)" box, whose button closes the page.
; This puts our own text (/data/leonida-ee/store.txt, written to SN_TEXT by the payload) and a single Back button into
; that same box, raised at once, so the game's own flow closes it and the page as before. Nothing else changes.
;
; Site 1 0x8B8C9A7 (ui_input_binding_send: call script_event_push 0x32643F0, 5 B) -> sel. Pass-through; only when the
; event is the pause menu's Store selection (listener 0x6E3C5C6B, item_selected 0xB841988C, index 2, list 0) it notes
; the time (game real-time ms clock 0xACF6200, runs in the pause menu).
; Site 2 0x8259DA9 (show_network_alert 0x8259B00: call alert_push_text 0x50A4C70, 5 B) -> net. Title 0x4197973E
; ("No Network Connection") within 5 s of a Store selection: title "Store" 0x487E79D9, our text, our buttons.
; Site 3 0x6B3F19A (script native 0xC98E688B5DA1FF94, tunable int: call 0x1899F10 with edi = hash, esi = default, 5 B)
; -> tun. The Store page's script reads tunable 0xA30317CF (default 10000 ms) every frame and calls the network gate
; once that much time has passed since the page opened. Within 5 s of a Store selection that read answers 0, so the
; gate (and our box) comes on the next frame instead of after 10 s. Every other tunable read goes to the game.
; Registers: all sites are calls, so rax, r11 and the flags are free; argument registers keep their values except
; the three net replaces. Game code pages are execute-only: data lives here in the own block.
BITS 64
DEFAULT REL
ORG 0xE803100

%define SN_PEND  ($$ + 0xC0)           ; u32 1 = Store selected, not yet answered
%define SN_MS    ($$ + 0xC4)           ; u32 clock ms of that selection
%define SN_COUNT ($$ + 0xC8)           ; u32 boxes replaced (for the log)
%define SN_BTNS  ($$ + 0xE0)           ; 5 x u32 label + u8 flags: Back 0x30E1321B in slot 0
%define SN_TEXT  ($$ + 0x100)          ; char[0x400], written by the payload
%define CLOCK_MS ($$ + (SN_CLOCK_MS - 0xE803100))

sel:
    cmp esi, 0x6E3C5C6B
    jne .go
    cmp dword [rdx], 0xB841988C
    jne .go
    cmp dword [rdx+4], 2
    jne .go
    cmp dword [rdx+8], 0
    jne .go
    mov r11d, [rel CLOCK_MS]
    mov [rel SN_MS], r11d
    mov dword [rel SN_PEND], 1
.go:
    jmp SN_EVENT_PUSH

    times 0x40-($-$$) db 0      ; net at 0xE803140

net:
    cmp esi, 0x4197973E
    jne .go
    cmp dword [rel SN_PEND], 0
    je .go
    mov eax, [rel CLOCK_MS]
    sub eax, [rel SN_MS]
    cmp eax, 5000
    ja .go
    mov dword [rel SN_PEND], 0
    inc dword [rel SN_COUNT]
    mov esi, 0x487E79D9
    lea rdx, [rel SN_TEXT]
    lea rcx, [rel SN_BTNS]
.go:
    jmp SN_ALERT_TEXT

    times 0x500-($-$$) db 0     ; tun at 0xE803600, after the text

tun:
    cmp edi, 0xA30317CF
    jne .go
    cmp esi, 10000
    jne .go
    cmp dword [rel SN_PEND], 0
    je .go
    mov eax, [rel CLOCK_MS]
    sub eax, [rel SN_MS]
    cmp eax, 5000
    ja .go
    xor eax, eax
    ret
.go:
    jmp SN_TUNABLE
