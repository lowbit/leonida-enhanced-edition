; Cash steps (payload only, own memory block 0xE81C000): notes when the game makes one of the cash screens, so the
; payload never has to search the script heap on its own account.
;
; The script VM makes every plain object in 0xDD99D0 (class, finalizer) and writes the class into it; the allocation
; itself is the call at 0xDD9A4D, which comes here instead: rbx = class, two stack arguments, and the callee's own
; registers as set up for 0xDD9F20. A class that is not in the list goes straight on to 0xDD9F20 (nothing is changed,
; not even the stack). For one that is, 0xDD9F20 is called with the same arguments and the new object's address goes
; into a ring of 16; the payload reads the count (+0x20) and then the ring, and checks every address it takes from it.
;
; The addresses above are 01.003.001's. In 01.002.001 the maker is 0xF9A650 and has one call for all objects, 0xF9A6E1, also
; for those with a finalizer: rbx, the arguments and the stack are the same there, and rax is free too.
;
; State (at 0xE81C100, zero when the own block is made; the payload writes only the classes):
;   +0x00 u64 classes[4] (0 = unused; no class is 0)    +0x20 u32 objects made    +0x30 u64 ring[16]
BITS 64
DEFAULT REL
%define CAVE  0xE81C000
%define STATE 0xE81C100
%define ALLOC CA_AL_ALLOC
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))      ; an RVA as a RIP-relative operand (ORG is the cave's RVA)

    lea rax, [R(STATE)]                ; rax is free: 0xDD9F20 does not take it
    cmp rbx, [rax]
    je .ours
    cmp rbx, [rax+0x08]
    je .ours
    cmp rbx, [rax+0x10]
    je .ours
    cmp rbx, [rax+0x18]
    je .ours
    jmp R(ALLOC)
.ours:
    sub rsp, 8                         ; rsp = 0 mod 16
    push qword [rsp+0x18]              ; the two stack arguments again, in their order
    push qword [rsp+0x18]
    call R(ALLOC)
    add rsp, 0x18
    test rax, rax
    jz .done
    mov ecx, 1
    lea rdx, [R(STATE)]
    lock xadd [rdx+0x20], ecx
    and ecx, 15
    mov [rdx+rcx*8+0x30], rax
.done:
    ret
