; ATM cash steps (payload only, own memory block 0xE803900). Pad read hook after the idea of Amirreza-HQ's
; hq-cash-control (MIT, third_party/hq-cash-control/LICENSE): same masking and one-read pulse.
;
; Entered through the scePadReadState GOT slot (RVA 0xA346878, in 01.002.001 0xA3EA780, the PLT's jmp [GOT]), so rsp = 8 mod 16 and the
; arguments are the game's: edi = pad handle, rsi = ScePadData* (+0 u32 buttons, +4 left stick X, Y, right stick X, Y,
; +8 / +9 analog L2 / R2). Calls what was in the slot before (state +0: libScePad's scePadReadState, or another mod's
; hook), then, only when the read succeeded and the payload has a cash picker open (state +0x08 non-zero) or a button
; it hid is still down (+0x38):
;   - the primary pad (the first handle with input, state +0x1C, 0 = none yet) has its raw buttons (bit 31, the
;     system's "intercepted" flag, cleared), analog L2 / R2 and left stick Y copied to the state for the payload;
;   - the buttons in state +0x0C are taken out of what the game sees, analog L2 / R2 zeroed when L2 or R2 is among
;     them, left stick X centred when state +0x1A is set, both sticks centred while every button is hidden;
;   - a button that was down while it was hidden stays hidden until it is let go (+0x38), also when the payload hides
;     it no longer: the game never sees the rest of an old press as a new one;
;   - when the payload has asked for a pulse (+0x24 != +0x28), the primary pad's read gets the button in +0x20 for
;     this one read.
; While the system intercepts the pad (bit 31 set: PS button menu and other overlays) the payload sees no buttons and
; no pulse is given (it waits for the next read the game owns).
; Dead man (+0x2C): every such read counts up and the payload sets it back to 0 every few ms. Past LEASE reads without
; the payload (killed, crashed, stalled) the hook clears +0x08 and +0x38 itself, so the game gets its whole input back.
; The return value is the called function's (0 on every path that touches the data). Registers: rbx, r12, r13 saved;
; rax, rcx, rdx, r8-r11 are scratch.
;
; State (64 B at 0xE803A80, zero when the own block is made; the payload writes +0x00 before the GOT slot):
;   +0x00 u64 next (the function the slot held)    +0x08 u32 active        +0x0C u32 mask buttons
;   +0x10 u32 raw buttons   +0x14 u32 raw reads     +0x18 u8 raw L2         +0x19 u8 raw R2
;   +0x1A u8 centre stick   +0x1B u8 raw left Y     +0x1C i32 primary pad   +0x20 u32 pulse button
;   +0x24 u32 pulse requests +0x28 u32 pulses taken +0x2C u32 dead man      +0x30 u64 calls
;   +0x38 u32 hidden until let go
BITS 64
DEFAULT REL
%define CAVE  0xE803900
%define STATE 0xE803A80
%define ALL   0x7fffffff
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))      ; an RVA as a RIP-relative operand (ORG is the cave's RVA)
%define LEASE 300                      ; pad reads (all pads) without the payload: a few seconds at 60 fps

    push rbx
    push r12
    push r13                           ; rsp = 0 mod 16 for the call
    mov ebx, edi
    mov r12, rsi
    lea r13, [R(STATE)]
    call [r13]
    inc qword [r13+0x30]
    test eax, eax
    jnz .done
    test r12, r12
    jz .done
    mov r10d, [r13+0x08]
    or r10d, [r13+0x38]
    jz .done

    inc dword [r13+0x2C]
    cmp dword [r13+0x2C], LEASE
    jbe .live
    mov [r13+0x08], eax                ; the payload stopped checking in: input back to the game
    mov [r13+0x38], eax
    jmp .done
.live:
    xor r10d, r10d                     ; what to hide: the mask, while a picker is open
    cmp dword [r13+0x08], 0
    cmovne r10d, [r13+0x0C]
    mov edx, [r12]                     ; what the game will see
    mov ecx, edx
    and ecx, ALL                       ; raw buttons
    movzx r8d, byte [r12+8]
    movzx r9d, byte [r12+9]
    test ecx, ecx                      ; a pad with input becomes the primary one
    jnz .claim
    cmp r8d, 40
    jae .claim
    cmp r9d, 40
    jae .claim
    cmp dword [r13+0x1C], 0
    jne .primary
.claim:
    mov [r13+0x1C], ebx
.primary:
    cmp [r13+0x1C], ebx
    jne .mask
    mov al, [r12+5]
    test edx, edx                      ; intercepted by the system: nothing pressed for the payload
    jns .own
    xor ecx, ecx
    xor r8d, r8d
    xor r9d, r9d
    mov al, 0x80
    jmp .rec
.own:
    mov r11d, r10d                     ; hidden now or before, and still down
    or r11d, [r13+0x38]
    and r11d, ecx
    mov [r13+0x38], r11d
.rec:
    mov [r13+0x10], ecx
    mov [r13+0x18], r8b
    mov [r13+0x19], r9b
    mov [r13+0x1B], al
    inc dword [r13+0x14]
    or r10d, [r13+0x38]

.mask:
    mov r11d, r10d
    not r11d
    and edx, r11d
    test r10d, 0x300                   ; L2 or R2 hidden: their analog values too
    jz .stick
    mov word [r12+8], 0
.stick:
    cmp dword [r13+0x08], 0
    je .store
    cmp dword [r13+0x0C], ALL
    jne .left
    mov dword [r12+4], 0x80808080
.left:
    cmp byte [r13+0x1A], 0
    je .pulse
    mov byte [r12+4], 0x80

.pulse:
    cmp [r13+0x1C], ebx
    jne .store
    test edx, edx                      ; no pulse into a system overlay
    js .store
    mov ecx, [r13+0x24]
    cmp ecx, [r13+0x28]
    je .store
    mov [r13+0x28], ecx                ; one request, one read
    or edx, [r13+0x20]
.store:
    mov [r12], edx
    xor eax, eax
.done:
    pop r13
    pop r12
    pop rbx
    ret
