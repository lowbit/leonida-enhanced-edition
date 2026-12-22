; GTA VI 01.003.001. Request 120 Hz on each screen open.
; IsOutputSupported / ConfigureOutput mode 15 from illusionyy / PS Patch System (Apache-2.0).
; Open-slot approach and flip-rate constants from HSgod.
; Entered via the PLT `jmp [GOT]`: rsp = 8 mod 16, the game's arguments untouched.
BITS 64
%ifndef CAVE
%define CAVE HZ_CAVE
%endif
ORG CAVE
%define B(a) [rel $$ + ((a) - CAVE)]
%define REAL HZ_S                 ; u64 real sceVideoOutOpen
%define ISP  HZ_S + 0x08          ; u64 sceVideoOutIsOutputSupported
%define CFG  HZ_S + 0x10          ; u64 sceVideoOutConfigureOutput
%define STAT HZ_S + 0x18          ; u32 0 pending, 1 = 120 Hz on, 2 = not supported / failed
%define R1   HZ_S + 0x1c          ; u32 IsOutputSupported result
%define R2   HZ_S + 0x20          ; u32 ConfigureOutput result
%define HND  HZ_S + 0x24          ; u32 handle returned by Open
%define NOPEN HZ_S + 0x28         ; u32 sceVideoOutOpen calls seen

open_entry:                  ; CAVE + 0
    push rbx                 ; rsp = 0 mod 16
    call qword B(REAL)       ; the real sceVideoOutOpen with the game's arguments
    mov ebx, eax
    mov B(HND), eax
    lock inc dword B(NOPEN)
    test eax, eax
    js .ret                  ; Open failed: leave it alone
                             ; v5: every screen open asks for 120 Hz (like HSgod's wrapper), no late call needed
    mov rax, B(ISP)
    test rax, rax
    jz .fail
    mov edi, ebx
    mov esi, 15
    xor edx, edx
    xor ecx, ecx
    xor r8d, r8d
    call rax
    mov B(R1), eax
    test eax, eax
    jle .fail
    mov rax, B(CFG)
    test rax, rax
    jz .fail
    mov edi, ebx
    mov esi, 15
    xor edx, edx
    xor ecx, ecx
    xor r8d, r8d
    call rax
    mov B(R2), eax
    test eax, eax
    jnz .fail
    mov dword B(STAT), 1
    jmp .ret
.fail:
    cmp dword B(STAT), 0
    jne .ret                 ; an earlier open already got 120 Hz: keep that result
    mov dword B(STAT), 2
.ret:
    mov eax, ebx
    pop rbx
    ret
