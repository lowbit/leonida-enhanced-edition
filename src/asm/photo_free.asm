; Photo Studio free camera: R3 alone, pressed and let go in Photo Studio = the camera stops going round the character and flies; R3 again
; goes back. The game's photo camera stays in charge: its look, field of view, roll, focus, depth of field and its stop at walls. Only the
; place it wants to stand at is another one.
; Site PF_SITE, in the update of the photo camera 0x45BDC90, used for nothing else: vmovdqu xmm5,[rbx+0x3B30], the place on the
; orbit. Behind it the game moves from the last place to this one, as far as walls let it. Comes by jmp, goes back by jmp.
; While it flies: left stick = forward, back, sideways, where the camera looks; R2 / L2 = up / down; speed = Photo Studio's own Speed.
;   The three sliders the same sticks move (sideways, height, distance on the orbit) are held, so the orbit waits as it was left.
;   L3, Photo Studio's own Reset Camera, goes back to the orbit too.
; R3 is the one button Photo Studio's list of controls does not name. Should it be the change between light and camera of the Lighting tab:
; a press counts only when nothing else is held and the camera has the sticks from press to release (PF_NO_INPUT).
; Places: float x y z and in w two s16, how many PF_SECTOR metres x and y are further. The sums are the game's own.
; Kept: ymm0 (saved behind the site) and every register the game saves across calls.
BITS 64
DEFAULT REL
%define CAVE      0xE828040
%define S         0xE828400       ; photo_studio.h struct pf_box, zero when the own block is made
%define FREE      0x00            ; u32 0 orbit, 1 free
%define ARMED     0x04            ; u32 R3 is down, and nothing else was
%define PREV      0x08            ; u32 held buttons in the last frame
%define LAST      0x0C            ; u32 FRAME_COUNT of the last frame
%define CAM       0x10            ; u64 the camera
%define HELD      0x18            ; 3 x f32 the sliders that are held
%define WAY       0x24            ; f32 seconds left on the way back to the orbit
%define CALLS     0x28            ; u32
%define TURNS     0x2C            ; u32 times R3 switched
%define NO_INPUT  0x420           ; of the photo director: how many want the camera to take no input
%define BACK_TIME 0.4
%define B_R3      0x400
%define B_L3      0x200
ORG CAVE
%define R(x)  ($$ + ((x) - CAVE))
%macro KF 2                       ; the page is execute-only: every constant is an immediate
        mov     eax, __float32__(%2)
        vmovd   %1, eax
%endmacro

        vmovdqu xmm5, [rbx + 0x3B30]
        lea     rsi, [R(S)]
        inc     dword [rsi + CALLS]
        mov     rdx, [R(PF_DIRECTOR)]
        test    rdx, rdx
        jz      .back
        cmp     [rdx + 0x2C0], rbx
        jne     .back
        lea     rdi, [R(PAD0)]
        mov     r8d, [rdi + 0x30]
        mov     r9d, [rsi + PREV]
        mov     [rsi + PREV], r8d
        mov     eax, [R(FRAME_COUNT)]
        mov     ecx, eax
        sub     ecx, [rsi + LAST]
        mov     [rsi + LAST], eax
        cmp     [rsi + CAM], rbx
        jne     .new
        cmp     ecx, 30                 ; not seen for a while: Photo Studio was closed
        ja      .new
        test    byte [rbx + 0xC4], 8    ; the camera's first frame
        jz      .same
.new:   mov     [rsi + CAM], rbx
        xor     eax, eax
        mov     [rsi + FREE], eax
        mov     [rsi + ARMED], eax
        mov     [rsi + WAY], eax
        jmp     .back

.same:  mov     r10d, [rdx + NO_INPUT]
        test    r10d, r10d
        jnz     .unarm
        test    r8d, r8d
        jz      .up
        cmp     r8d, B_R3
        jne     .unarm
        test    r9d, r9d
        jnz     .mode
        mov     dword [rsi + ARMED], 1
        jmp     .mode
.up:    cmp     dword [rsi + ARMED], 0
        je      .mode
        mov     [rsi + ARMED], r8d
        inc     dword [rsi + TURNS]
        cmp     dword [rsi + FREE], 0
        jne     .orbit
        mov     dword [rsi + FREE], 1
        mov     rax, [rdx + 0x380]
        mov     [rsi + HELD], rax
        mov     eax, [rdx + 0x38C]
        mov     [rsi + HELD + 8], eax
        jmp     .mode
.orbit: mov     dword [rsi + FREE], 0
        mov     dword [rsi + WAY], __float32__(BACK_TIME)
        jmp     .mode
.unarm: mov     dword [rsi + ARMED], 0
.mode:  cmp     dword [rsi + FREE], 0
        je      .way
        test    r8d, B_L3
        jz      .time
        mov     dword [rsi + FREE], 0
        mov     dword [rsi + WAY], __float32__(BACK_TIME)
.way:   cmp     dword [rsi + WAY], 0
        je      .back

        ; seconds of this frame, in xmm7
.time:  mov     eax, [R(FRAME_US)]
        lea     ecx, [rax - 1]
        cmp     ecx, 100000
        jb      .us
        mov     eax, 16667
.us:    vxorps  xmm7, xmm7, xmm7
        vcvtsi2ss xmm7, xmm7, eax
        KF      xmm1, 0.000001
        vmulss  xmm7, xmm7, xmm1
        ; the last place, in xmm6: where the game's stop at walls left the camera, and where it stands when that has none
        vmovdqu xmm6, [rbx + 0x6F30]
        vpxor   xmm1, xmm6, [R(PF_NOWHERE)]
        vptest  xmm1, xmm1
        jnz     .last
        vmovdqu xmm6, [rbx + 0x50]
.last:  mov     byte [rbx + 0x6D5C], 0  ; the orbit's own pull towards the character when a wall is between them
        cmp     dword [rsi + FREE], 0
        je      .home

        mov     rax, [rsi + HELD]       ; the sliders, and what they blend to
        mov     [rdx + 0x380], rax
        mov     [rdx + 0x3A0], rax
        mov     eax, [rsi + HELD + 8]
        mov     [rdx + 0x38C], eax
        mov     [rdx + 0x3AC], eax
        vmovdqa xmm5, xmm6
        test    r10d, r10d
        jnz     .back                   ; the sticks move a light, or the menu is busy: it stands still
        KF      xmm4, 10.0
        vmulss  xmm4, xmm4, [rdx + 0x39C]
        vmulss  xmm4, xmm4, xmm7        ; metres in this frame
        vmulss  xmm1, xmm4, [rdi + 0x3C]
        vbroadcastss xmm1, xmm1
        vmulss  xmm2, xmm4, [rdi + 0x38]
        vbroadcastss xmm2, xmm2
        vmulps  xmm3, xmm2, [rbx + 0x20]
        vfnmadd231ps xmm3, xmm1, [rbx + 0x30]   ; the stick is -1 when it points forward
        vmovss  xmm1, [rdi + 0x4C]      ; R2
        vsubss  xmm1, xmm1, [rdi + 0x48]; L2
        vmulss  xmm1, xmm1, xmm4
        vinsertps xmm1, xmm1, xmm1, 0x2B
        vaddps  xmm3, xmm3, xmm1
        jmp     .put

.home:  vmovss  xmm4, [rsi + WAY]
        vmovdqu xmm1, [R(PF_NOWHERE)]
        vmovdqu [rbx + 0x6F30], xmm1    ; no stop at walls on the way: it has to arrive
        vucomiss xmm7, xmm4
        jb      .part
        mov     dword [rsi + WAY], 0
        jmp     .back
.part:  vsubss  xmm1, xmm4, xmm7
        vmovss  [rsi + WAY], xmm1
        vdivss  xmm4, xmm7, xmm4
        vbroadcastss xmm4, xmm4
        vpsubw  xmm2, xmm5, xmm6
        vsubps  xmm3, xmm5, xmm6
        vblendps xmm3, xmm3, xmm2, 8
        vpshufb xmm2, xmm3, [R(PF_SPREAD)]
        vpsrad  xmm2, xmm2, 16
        vcvtdq2ps xmm2, xmm2
        vfmadd132ps xmm2, xmm3, [R(PF_SECTORS)]
        vmulps  xmm3, xmm2, xmm4

        ; the last place and xmm3 metres more
.put:   vaddps  xmm3, xmm3, xmm6
        vbroadcastss xmm1, [R(PF_SECTOR)]
        vdivps  xmm2, xmm3, xmm1
        vroundps xmm2, xmm2, 3
        vfnmadd213ps xmm1, xmm2, xmm3
        vblendps xmm3, xmm3, xmm1, 3
        vcvttps2dq xmm2, xmm2
        vpackssdw xmm2, xmm2, xmm2
        vpbroadcastd xmm2, xmm2
        vpaddw  xmm2, xmm2, xmm6
        vblendps xmm5, xmm3, xmm2, 8
.back:  jmp     R(PF_SITE + 8)
