; Photo Studio autofocus: the focus distance follows the character until the player moves the Focus Distance slider.
; Site PA_SITE, in the photo camera's settings 0x4AED0C0: vmovss [r13+0x208],xmm7, the focus distance in metres the slider asks for
; (the lowest one at r12+0x60, the highest at r12+0x64, in between in a straight line). Comes by jmp, goes back by jmp.
; The distance is the one the game itself starts Photo Studio with (0x45C0DCD): from the camera to the character, along the camera's view.
; The slider counts as moved when it stands further than one and a half of its 1000 steps from where it stood in the first second.
; Put back there, by hand or with Restore Default, it is autofocus again. Nobody in front of the camera: the slider's distance.
; Kept: xmm1 (stored behind the site) and every register the game saves across calls.
BITS 64
DEFAULT REL
%define CAVE      0xE828440
%define S         0xE828600       ; photo_studio.h struct pa_box
%define LAST      0x00            ; u32 FRAME_COUNT of the last frame
%define FRAMES    0x04            ; u32 frames since Photo Studio was opened, up to FIRST
%define START     0x08            ; f32 the slider then
%define CALLS     0x0C            ; u32
%define OURS      0x10            ; u32 frames with our distance
%define METRES    0x14            ; f32 the last one
%define FIRST     60
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))
%macro KF 2
        mov     eax, __float32__(%2)
        vmovd   %1, eax
%endmacro

        lea     rsi, [R(S)]
        inc     dword [rsi + CALLS]
        mov     rdx, [R(PF_DIRECTOR)]
        test    rdx, rdx
        jz      .put
        mov     rcx, [rdx + 0x2C0]
        test    rcx, rcx
        jz      .put
        mov     eax, [R(FRAME_COUNT)]
        mov     edi, eax
        sub     edi, [rsi + LAST]
        mov     [rsi + LAST], eax
        cmp     edi, 30                 ; not seen for a while: Photo Studio was closed
        jbe     .open
        mov     dword [rsi + FRAMES], 0
.open:  vmovss  xmm2, [rdx + 0x398]     ; the slider, 0 to 1
        cmp     dword [rsi + FRAMES], FIRST
        jae     .moved
        inc     dword [rsi + FRAMES]
        vmovss  [rsi + START], xmm2
.moved: vsubss  xmm2, xmm2, [rsi + START]
        mov     eax, 0x7FFFFFFF
        vmovd   xmm3, eax
        vandps  xmm2, xmm2, xmm3
        KF      xmm3, 0.0015
        vucomiss xmm2, xmm3
        ja      .put
        mov     rax, [R(PA_WHO)]
        test    rax, rax
        jnz     .who
        mov     rax, [R(PA_WHO_ELSE)]
        test    rax, rax
        jz      .put
.who:   vmovdqu xmm2, [rax + 0x70]
        vmovdqu xmm3, [rcx + 0x50]
        vpsubw  xmm4, xmm2, xmm3
        vsubps  xmm2, xmm2, xmm3
        vblendps xmm2, xmm2, xmm4, 8
        vpshufb xmm3, xmm2, [R(PF_SPREAD)]
        vpsrad  xmm3, xmm3, 16
        vcvtdq2ps xmm3, xmm3
        vfmadd132ps xmm3, xmm2, [R(PF_SECTORS)]
        vdpps   xmm3, xmm3, [rcx + 0x30], 0x71
        KF      xmm2, 0.1
        vmaxss  xmm2, xmm2, [r12 + 0x60]
        vucomiss xmm3, xmm2
        jbe     .put
        vmovaps xmm7, xmm3
        vmovss  [rsi + METRES], xmm3
        inc     dword [rsi + OURS]
.put:   vmovss  [r13 + 0x208], xmm7
        jmp     R(PA_SITE + 9)
