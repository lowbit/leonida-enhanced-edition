; GTA VI PPSA38500 01.003.001. Third and first person FOV as percentages of tan(FOV / 2).
; The payload writes S_N and S_NFP. Zero and 100 both leave the game's value unchanged.
; There are no FOV presets or letterbox constants in this build.
; C1 and C2 filter on the global display aspect. R1 updates the render slot.
; P1 uses the aspect in xmm1. Only 16:9 within 2% and angles below 160 degrees qualify.
; GPL-3.0, filter and widening rule derived from Kemerd / VIctory-NVIDIA-RT.
bits 64
%define ASP_LO    0x3FDF0123
%define ASP_RANGE 0x91A2C
%define FOV_MAX   0x43200000
%define PI_360    0x3C0EFA35
%define STEP      0x3C23D70A
%define R360_PI   0x42E52EE1
%ifndef CAVE
%define CAVE FOV_CAVE
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)

%define G_ASPECT     FOV_G_ASPECT
%define G_DEBUGFLAGS FOV_G_DEBUGFLAGS
%define S_N          FOV_S
%define S_NFP        FOV_SFP
%define ISFP         FOV_FP_CAVE  ; fov_fp.asm (second, small cave)

%define RET_C1  FOV_BACK_C1
%define RET_C2  FOV_BACK_C2
%define RET_R1  FOV_BACK_R1
%define RET_P1  FOV_BACK_P1

; ---- C1: 0x97C0AB  (was vmovss xmm0, [rbp-0xe30])
c1:     call    cfov
        jmp     RVA(RET_C1)

; ---- C2: 0x97C1A0  (was vmovsd xmm0, [rbp-0xe30] = {FOV, near})
c2:     call    cfov
        vpinsrd xmm0, xmm0, [rbp-0xe2c], 1
        jmp     RVA(RET_C2)

; ---- R1: 0x979C75  (was test byte [0xD742854], 4). rbx = render slot array, r12 = slot index.
r1:     push    rax
        push    rcx
        push    rdx
        imul    rdx, r12, 0xB0
        add     rdx, rbx
        mov     ecx, [rel RVA(G_ASPECT)]
        mov     eax, [rdx+0x1CC0+0x50]
        call    widen
        mov     [rdx+0x1CC0+0x50], eax
        pop     rdx
        pop     rcx
        pop     rax
        test    byte [rel RVA(G_DEBUGFLAGS)], 4     ; the original instruction (sets the flags)
        jmp     RVA(RET_R1)

; ---- P1: 0x173A35C  (was vmovss [rbx+0x6dc], xmm1) in grcViewport::Perspective(xmm0 fov, xmm1 aspect)
p1:     push    rax
        push    rcx
        vmovd   ecx, xmm1
        vmovd   eax, xmm0
        call    widen
        vmovd   xmm0, eax
        pop     rcx
        pop     rax
        vmovss  [rbx+0x6dc], xmm1
        jmp     RVA(RET_P1)

; ---- cfov: xmm0 := widen([rbp-0xe30]) (upper lanes zero, as the original vmovss). Keeps every GPR.
cfov:   push    rax
        push    rcx
        mov     ecx, [rel RVA(G_ASPECT)]
        mov     eax, [rbp-0xe30]
        call    widen
        vmovd   xmm0, eax
        pop     rcx
        pop     rax
        ret

; ---- widen: eax = FOV bits (degrees, vertical), ecx = aspect bits -> eax. Clobbers ecx and flags only.
widen:  sub     ecx, ASP_LO
        cmp     ecx, ASP_RANGE
        ja      .r                      ; not the 16:9 perspective
        cmp     eax, FOV_MAX
        jae     .r                      ; >= 160, negative, NaN
        push    rax
        lea     rax, [rel RVA(S_N)]
        call    RVA(ISFP)
        jne     .tp
        add     rax, S_NFP - S_N
.tp:    mov     ecx, [rax]              ; payload value
        pop     rax
        jecxz   .r
        sub     ecx, 100                ; n = pct - 100
        jz      .r
        sub     rsp, 8
        mov     [rsp+4], ecx            ; n
        mov     [rsp], eax
        fld     dword [rsp]
        mov     dword [rsp], PI_360     ; degrees -> half angle in radians
        fmul    dword [rsp]
        fptan                           ; st0 = 1, st1 = t
        fstp    st0
        fld     st0
        fimul   dword [rsp+4]
        mov     dword [rsp], STEP       ; 0.01
        fmul    dword [rsp]
        faddp   st1, st0                ; * (1 + n/100) = * pct/100
        fld1
        fpatan                          ; atan(t'), always < 90 deg
        mov     dword [rsp], R360_PI    ; half angle in radians -> full angle in degrees
        fmul    dword [rsp]
        fstp    dword [rsp]
        mov     eax, [rsp]
        add     rsp, 8
.r:     ret
