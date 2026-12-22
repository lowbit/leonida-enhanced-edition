; Ultrawide: projection caves (nasm, flat binary at CAVE).
; Assembled twice: -DTARGET=0x40155555 (the aspect as a float, 21:9) gives gW21, -DTARGET=0x40638e39 (32:9) gW32.
;
; Method ported from Kemerd / VIctory-NVIDIA-RT (GPL-3), crates/victory-gpu/src/aspect.rs:
;   - projection() filter: only a projection whose aspect sits at the console 16:9 within 2 %
;     (CONSOLE_ASPECT, ASPECT_TOLERANCE) is touched; anything else (shadow cascades, cube maps,
;     orthographic UI) is left alone;
;   - tune(): keep the vertical field the game authored and widen the horizontal one
;     (_11 = _22 / target aspect).
; VIctory rewrites the finished matrix in memory on PC. On PS5 we do the same maths one step
; earlier, where RAGE builds the matrix (grcViewport, see ULTRAWIDE.md), so every value derived
; from it (tanH/tanV, both projection matrices, the previous-frame copy, frustum) agrees.
;
; Anamorphic (ultrawide screen set to stretch a 16:9 signal): aspect := TARGET, the
;          vertical FOV is kept (VIctory's _11 = _22 / aspect exactly).
;
; Rules kept: no data reads from the cave (execute-only page): constants are immediates; the
; only memory read is GTA's own stack frame / bss. No imports are called (x87 fptan/fpatan
; for tan/atan), so no stack alignment is needed. Licence of this file: GPL-3.0 (derived logic).

bits 64
%ifndef CAVE
%define CAVE UW_CAVE
%endif
org CAVE
%define RVA(x) ($$ + (x) - CAVE)
%define ASP_LO    0x3FDF0123
%define ASP_RANGE 0x00091A2C

%define G_ASPECT     FOV_G_ASPECT ; float: display aspect (w/h), written by 0x3D1DCCA / 0x6E923B3

; return addresses (instruction after each patched one)
%define RET_P1  FOV_BACK_P1
%define RET_A1  FOV_BACK_A1

; ---- P1: hook 0x173A35C  (was: vmovss [rbx+0x6dc], xmm1) = the join in grcViewport::Perspective
;          (0x173A330: xmm0 fov, xmm1 aspect, xmm2 near, xmm3 far; aspect 0 = from the window).
p1:
        vmovd   eax, xmm1
        sub     eax, ASP_LO
        cmp     eax, ASP_RANGE
        ja      .k
        mov     eax, TARGET
        vmovd   xmm1, eax
.k:     vmovss  [rbx+0x6dc], xmm1
        jmp     RVA(RET_P1)

; ---- A1: hook 0x97C05C  (was: vmovss xmm1, [0xE6D8238]) = the display aspect the camera
;          function copies to [rbp-0xef0] (current) and later to +0x88c (previous frame).
a1:
        vmovss  xmm1, [rel RVA(G_ASPECT)]
        vmovd   eax, xmm1
        sub     eax, ASP_LO
        cmp     eax, ASP_RANGE
        ja      .k
        mov     eax, TARGET
        vmovd   xmm1, eax
.k:     jmp     RVA(RET_A1)
