; Better Aim row (vipatch.c stick_aim.h): on foot, with L2 held and the weapon up, the right stick turns the camera here and not through
; the game's own look code. A speed in degrees for each axis, a round dead zone that starts from 0 at its edge, one curve. The turn is 0 in
; the frame the stick is back in the dead zone. Two things grow while it is out of it, and begin again with every stop: the smoothing (from 0 to the
; whole speed in EASE's time, so a tap turns a little) and, with the stick at its rim, the boost.
; The gyro code (gyro/stub.asm) ends in a jump to here in every frame, also with Gyro Aim off; the last two lines are the game's instruction of
; its site again and the way back. rax = scePadReadState result, rbx = pad object, rbp-0xA0 = ScePadData; only rax has to stay as it is.
; The turn is added to what the camera's heading and pitch are now, as Gyro Aim does, so what the game itself adds to them stays. Then the stick's
; two bytes are centred, and the game does not turn the camera too. The fields, the weapon state and the check of the camera: gyro/gyro.c.
; Nothing is changed, and the stick stays the game's: off, without L2, weapon down, in a vehicle (only looked at), in Freecam, with a wheel open or
; the game paused, and with a camera that is not one of the two or whose heading is not where it looks.
;   t = (length - dead zone) / (1 - dead zone), at most 1      speed = full * t * (share + (1 - share) * t * t) * eased * (1 + boost * boosted)
; A camera narrower than 50 degrees (sights, scopes) turns slower by its angle. Time: the pad's own clock (us).
; OTHERS counts how far heading and pitch moved from one frame to the next beyond our turn: the game's own part, or Gyro Aim's.
; nasm -f bin -o stick_aim.bin stick_aim.asm
BITS 64
%define CAVE   0xE826000
%define S      0xE826700          ; struct sa_box, stick_aim.h; zero when the own block is made
%define ON     0x00               ; u32 0 / 1, 2 = only look: the stick stays the game's
%define FULL   0x04               ; f32 radians a second with the stick at its rim, left / right
%define DEAD   0x08               ; f32 0 to 0.5
%define SHARE  0x0C               ; f32 0 to 1, 1 = a straight line
%define CROSS  0x10               ; f32 0 to 0.5: so much of the longer way is taken off the shorter one
%define INVERT 0x14               ; u32 the game's Inverted Controls: Look: 1 up / down, 2 left / right; + 4 = keep the turn (KEPT)
%define FULLUP 0x18               ; f32 the same, up / down
%define EASE   0x1C               ; f32 1 / seconds from a standing camera to the whole speed
%define BOOST  0x20               ; f32 0 = none, 1 = twice as fast, left / right
%define RISE   0x24               ; f32 1 / seconds until the boost is whole
%define BOOSTUP 0x28              ; f32 the same as BOOST, up / down
%define ZONE   0x2C               ; f32 steps of the stick, 127 = the rim: the tweak zone, in which the stick's place itself moves the aim
%define TWEAK  0x30               ; f32 radians the aim is moved by at the zone's edge and beyond, 0 = off
%define HINT   0x34               ; f32 steps of the stick the game still gets, the same way: its aim assist works while the stick is moved. 0 = none
%define FRAMES 0x38               ; u32 frames it was on
%define TURNED 0x3C               ; u32 frames it had the stick
%define LOST   0x40               ; 2 x u32 aiming frames without a camera we know, on foot and in a vehicle: the game's own stick
%define THEN   0x48               ; u64 the pad's clock, last frame
%define CAMERA 0x50               ; u64 the camera in the last frame with a KIND
%define LEFT   0x58               ; f32 heading and pitch as that frame left them
%define OTHERS 0x60               ; 5 x {u32 frames, f32 heading, f32 pitch (radians, without their sign), 0}: behind a frame of KIND 1 to 5
%define STRANGE 0xB0              ; u64 the class of the last camera that is not one of the two, while aiming
%define KIND   0xB8               ; u32 the last frame: 1 the stick in the middle, 2 straight up or down, 3 another way, 4 in a vehicle with the
                                  ; stick in the middle, 5 on foot without L2 and the stick straight up or down, 0 none of them
%define RODE   0xBC               ; u32 frames in a vehicle with L2 and the weapon up
%define BRAKED 0xC0               ; u32 frames in a vehicle with L2 and the weapon not up
%define EASED  0xC8               ; f32 0 to 1 how much of the speed the last frame had
%define BOOSTED 0xCC              ; f32 0 to 1 how much of the boost
%define TWEAKED 0xD0              ; u32 FRAMES in the last frame with a tweak: an older one does not count
%define MOVED  0xD4               ; 2 x f32 where the tweak had the aim in that frame, right and down
%define LAST   0xE0               ; 2 x f32 the turn of the last frame, right and down; 0 when it had none
%define ADDED  0xE8               ; 2 x f32 what the game had put on top then (recoil)
%define KEPT   0xF0               ; u32 frames in which the game had taken a turn back. In the sights it does so at times, by just our turn of the frame
                                  ; before, and the view stands still. With the stick moved such a part is put back, never more than that turn, and not
                                  ; while the recoil moves: that stays the game's
%define PAD    rbp - 0xA0
%define FOV    FC_GCAM + 0x50     ; f32 degrees: the field asm/fov.asm takes from the same frame
ORG CAVE
%define R(x) rel $$ + ((x) - CAVE)
%macro KF 2                       ; KF xmm, number
        mov     ecx, __float32__(%2)
        vmovd   %1, ecx
%endmacro

        push    rax
        sub     rsp, 16
        lea     rcx, [R(PAD0)]
        cmp     rbx, rcx
        jne     .out
        lea     rsi, [R(S)]
        mov     r9d, [rsi + KIND]
        mov     dword [rsi + KIND], 0
        test    eax, eax
        jne     .out
        cmp     byte [PAD + 0x4C], 0            ; connected
        je      .out
        mov     rax, [PAD + 0x50]
        mov     rdx, rax
        sub     rdx, [rsi + THEN]
        mov     [rsi + THEN], rax
        cmp     dword [rsi + ON], 0
        je      .out
        inc     dword [rsi + FRAMES]
        mov     r11, [rsi + EASED]              ; both; only a frame that turns puts them back
        mov     qword [rsi + EASED], 0
        cmp     dword [R(FC_S)], 0
        jne     .out
        test    word [R(UI_TIME_FLAGS)], 0xFF04
        jnz     .out
        xor     r10d, r10d                      ; 1 = in a vehicle, 2 = on foot without L2: looked at only
        mov     rax, [R(RADIO_OBJECT)]
        test    rax, rax
        jz      .foot
        cmp     qword [rax + 0xF98], 0
        setne   r10b
.foot:  test    dword [PAD], 0x100              ; L2
        jnz     .aims
        test    r10d, r10d
        jnz     .out
        mov     r10d, 2
.aims:  mov     rax, [R(GY_DIRECTOR)]
        mov     rcx, rax
        shr     rcx, 32
        jz      .lost
        test    al, 7
        jnz     .lost
        cmp     r10d, 2
        je      .view
        cmp     byte [rax + 0x300], 1           ; weapon up
        je      .up
        add     [rsi + BRAKED], r10d
        jmp     .out
.up:    add     [rsi + RODE], r10d
.view:  mov     rdi, [rax + 0x230]
        mov     rcx, rdi
        shr     rcx, 32
        jz      .lost
        test    dil, 15
        jnz     .lost
        mov     rax, [rdi]
        mov     r8d, 0x2E70
        lea     rcx, [R(GY_VT_TP)]
        cmp     rax, rcx
        je      .cam
        mov     r8d, 0x2CA0
        lea     rcx, [R(GY_VT_FP)]
        cmp     rax, rcx
        je      .cam
        cmp     r10d, 2
        je      .out
        mov     [rsi + STRANGE], rax
        jmp     .lost
.cam:   add     r8, rdi                         ; heading, pitch behind it, their limits 0x20 before them
        fld     dword [rdi + 0x30]
        fchs
        fld     dword [rdi + 0x34]
        fpatan                                  ; where it looks
        fstp    dword [rsp]
        KF      xmm6, 3.14159274
        KF      xmm7, 6.28318548
        mov     eax, 0x7FFFFFFF
        vmovd   xmm5, eax
        vmovss  xmm0, [r8 + 0x48]               ; the heading of the picture. Not [r8]: on a train that turns, that one stays behind
        vsubss  xmm0, xmm0, [rsp]
        call    .apart
        KF      xmm1, 0.25
        vucomiss xmm1, xmm0
        jbe     .lost                           ; also when it is no number

        test    r9d, r9d
        jz      .stick
        cmp     [rsi + CAMERA], rdi
        jne     .stick
        shl     r9d, 4
        lea     rax, [rsi + r9 + OTHERS - 16]
        inc     dword [rax]
        vmovss  xmm0, [r8]
        vsubss  xmm0, xmm0, [rsi + LEFT]
        call    .apart
        vaddss  xmm0, xmm0, [rax + 4]
        vmovss  [rax + 4], xmm0
        vmovss  xmm0, [r8 + 4]
        vsubss  xmm0, xmm0, [rsi + LEFT + 4]
        vandps  xmm0, xmm0, xmm5
        vaddss  xmm0, xmm0, [rax + 8]
        vmovss  [rax + 8], xmm0
.stick: mov     [rsi + CAMERA], rdi
        mov     r9, [rsi + LAST]
        mov     qword [rsi + LAST], 0
        mov     rdi, [r8 + 0x60]
        mov     rax, rdi
        xchg    rdi, [rsi + ADDED]
        xor     rdi, rax                        ; 0 = the recoil stands still
        movzx   eax, byte [PAD + 6]
        movzx   ecx, byte [PAD + 7]
        sub     eax, 128
        sub     ecx, 128
        vxorps  xmm0, xmm0, xmm0
        vcvtsi2ss xmm1, xmm0, eax               ; right +
        vcvtsi2ss xmm2, xmm0, ecx               ; down +
        vmulss  xmm3, xmm1, xmm1
        vmulss  xmm4, xmm2, xmm2
        vaddss  xmm3, xmm3, xmm4
        vsqrtss xmm3, xmm3, xmm3                ; length, 127 = the rim
        vmovaps xmm15, xmm3
        KF      xmm4, 127.0
        vdivss  xmm4, xmm3, xmm4
        vsubss  xmm4, xmm4, [rsi + DEAD]
        vandps  xmm8, xmm1, xmm5                ; how far to the side, how far up or down
        vandps  xmm9, xmm2, xmm5
        mov     eax, 1
        vucomiss xmm4, xmm0
        jbe     .kind
        mov     eax, 2
        vmulss  xmm3, xmm9, [rsi + CROSS]
        vucomiss xmm8, xmm3
        jbe     .kind
        mov     eax, 3
.kind:  mov     ecx, eax
        cmp     r10d, 1
        jb      .ours
        add     ecx, 3                          ; 1 in a vehicle -> 4, 2 without L2 -> 5
        cmp     eax, r10d
        jne     .keep
        mov     [rsi + KIND], ecx
        jmp     .keep
.ours:  mov     [rsi + KIND], ecx
        cmp     dword [rsi + ON], 1
        jne     .keep
        mov     word [PAD + 6], 0x8080
        inc     dword [rsi + TURNED]
        cmp     eax, 1
        je      .alone
        vminss  xmm12, xmm15, [rsi + HINT]
        vdivss  xmm12, xmm12, xmm15
        vmulss  xmm13, xmm1, xmm12
        vcvtss2si ecx, xmm13
        add     [PAD + 6], cl
        vmulss  xmm13, xmm2, xmm12
        vcvtss2si ecx, xmm13
        add     [PAD + 7], cl
        test    byte [rsi + INVERT], 4
        jz      .alone
        test    rdi, rdi
        jnz     .alone
        vmovq   xmm10, r9
        vxorps  xmm11, xmm11, xmm11
        vsubps  xmm10, xmm11, xmm10             ; how the turn changed heading and pitch
        vmovsd  xmm12, [rsi + LEFT]
        vmovsd  xmm13, [r8]
        vsubps  xmm12, xmm12, xmm13             ; what is missing of it now
        vmaxps  xmm14, xmm10, xmm11
        vminps  xmm12, xmm12, xmm14
        vminps  xmm14, xmm10, xmm11
        vmaxps  xmm12, xmm12, xmm14             ; from nothing to all of it
        vmovq   rcx, xmm12
        shl     rcx, 1                          ; -0 is nothing too
        jz      .alone
        vaddps  xmm13, xmm13, xmm12
        vmovlps [r8], xmm13
        inc     dword [rsi + KEPT]
.alone:
        mov     dword [rsp + 4], 0              ; the tweak's step in this frame, right and down
        mov     dword [rsp + 12], 0
        cmp     dword [rsi + TWEAK], 0
        je      .plain
        vmaxss  xmm12, xmm15, [rsi + ZONE]
        vmovss  xmm13, [rsi + TWEAK]
        vdivss  xmm13, xmm13, xmm12
        vmulss  xmm12, xmm1, xmm13              ; the aim's place: it goes back with the stick
        vmulss  xmm13, xmm2, xmm13
        mov     ecx, [rsi + FRAMES]
        mov     edi, [rsi + TWEAKED]
        mov     [rsi + TWEAKED], ecx
        dec     ecx
        jz      .began                          ; the first one of all: TWEAKED is 0 then too
        cmp     ecx, edi
        jne     .began                          ; the first frame of aiming: from wherever the stick is
        vsubss  xmm14, xmm12, [rsi + MOVED]
        vmovss  [rsp + 4], xmm14
        vsubss  xmm14, xmm13, [rsi + MOVED + 4]
        vmovss  [rsp + 12], xmm14
.began: vmovss  [rsi + MOVED], xmm12
        vmovss  [rsi + MOVED + 4], xmm13
        cmp     eax, 1
        jne     .plain                          ; xmm5 is still the mask there
        KF      xmm5, 1.0
        vmovaps xmm1, xmm0                      ; in the dead zone: the tweak alone
        vmovaps xmm2, xmm0
        jmp     .zoom
.plain: cmp     eax, 1
        je      .keep
        ; The thumb is never quite straight: shorter way = (shorter - CROSS * longer) / (1 - CROSS), not under 0. A true diagonal stays one.
        KF      xmm3, 1.0
        vsubss  xmm3, xmm3, [rsi + CROSS]
        vandnps xmm10, xmm5, xmm1               ; the signs
        vandnps xmm11, xmm5, xmm2
        vmulss  xmm1, xmm9, [rsi + CROSS]
        vmulss  xmm2, xmm8, [rsi + CROSS]
        vsubss  xmm1, xmm8, xmm1
        vsubss  xmm2, xmm9, xmm2
        vdivss  xmm1, xmm1, xmm3
        vdivss  xmm2, xmm2, xmm3
        vmaxss  xmm1, xmm1, xmm0
        vmaxss  xmm2, xmm2, xmm0
        vucomiss xmm8, xmm9
        jb      .across
        vmovaps xmm1, xmm8
        jmp     .signs
.across: vmovaps xmm2, xmm9
.signs: vmulss  xmm3, xmm1, xmm1
        vmulss  xmm8, xmm2, xmm2
        vaddss  xmm3, xmm3, xmm8
        vsqrtss xmm3, xmm3, xmm3                ; the way's own length now: the speed comes from the stick's
        vorps   xmm1, xmm1, xmm10
        vorps   xmm2, xmm2, xmm11
        KF      xmm5, 1.0
        vsubss  xmm0, xmm5, [rsi + DEAD]
        vdivss  xmm4, xmm4, xmm0
        vminss  xmm4, xmm4, xmm5                ; t
        vmovss  [rsp + 8], xmm4
        vsubss  xmm0, xmm5, [rsi + SHARE]
        vmulss  xmm0, xmm0, xmm4
        vmulss  xmm0, xmm0, xmm4
        vaddss  xmm0, xmm0, [rsi + SHARE]
        vmulss  xmm0, xmm0, xmm4
        vdivss  xmm0, xmm0, xmm3                ; the part of the speed for each step of the stick
        lea     rax, [rdx - 2001]
        cmp     rax, 98 * 1000 - 2              ; 2 to 100 ms
        jbe     .time
        mov     edx, 25000                      ; the first frame, or after a stop
.time:  vcvtsi2ss xmm3, xmm3, edx
        KF      xmm4, 0.000001
        vmulss  xmm3, xmm3, xmm4
        vmulss  xmm0, xmm0, xmm3
        vmovd   xmm8, r11d
        vmulss  xmm9, xmm3, [rsi + EASE]
        vaddss  xmm8, xmm8, xmm9
        vminss  xmm8, xmm8, xmm5
        vmovss  [rsi + EASED], xmm8
        vmulss  xmm0, xmm0, xmm8
        KF      xmm9, 0.95
        vucomiss xmm9, [rsp + 8]
        ja      .calm                           ; not at the rim
        shr     r11, 32
        vmovd   xmm8, r11d
        vmulss  xmm9, xmm3, [rsi + RISE]
        vaddss  xmm8, xmm8, xmm9
        vminss  xmm8, xmm8, xmm5
        vmovss  [rsi + BOOSTED], xmm8
.calm:
.zoom:  vmovaps xmm9, xmm5
        vmovss  xmm3, [R(FOV)]
        KF      xmm4, 50.0
        vucomiss xmm4, xmm3
        jbe     .wide
        vucomiss xmm3, xmm5
        jbe     .wide
        vdivss  xmm9, xmm3, xmm4
.wide:  vmulss  xmm0, xmm0, xmm9
        vmulss  xmm1, xmm1, xmm0
        vmulss  xmm2, xmm2, xmm0
        vmulss  xmm1, xmm1, [rsi + FULL]
        vmulss  xmm2, xmm2, [rsi + FULLUP]
        vmovss  xmm3, [rsi + BOOSTED]
        vmulss  xmm4, xmm3, [rsi + BOOST]
        vmulss  xmm3, xmm3, [rsi + BOOSTUP]
        vaddss  xmm4, xmm4, xmm5
        vaddss  xmm3, xmm3, xmm5
        vmulss  xmm1, xmm1, xmm4
        vmulss  xmm2, xmm2, xmm3
        vmulss  xmm3, xmm9, [rsp + 4]
        vmulss  xmm4, xmm9, [rsp + 12]
        vaddss  xmm1, xmm1, xmm3
        vaddss  xmm2, xmm2, xmm4
        mov     eax, [rsi + INVERT]
        vxorps  xmm0, xmm0, xmm0
        test    al, 2
        jz      .right
        vsubss  xmm1, xmm0, xmm1
.right: test    al, 1
        jz      .down
        vsubss  xmm2, xmm0, xmm2
.down:  vunpcklps xmm3, xmm1, xmm2
        vmovlps [rsi + LAST], xmm3
        vucomiss xmm6, xmm1                     ; a turn of half a circle or more, or no number: never into the camera
        jbe     .keep
        vaddss  xmm3, xmm1, xmm6
        vucomiss xmm3, xmm0
        jbe     .keep
        vmovss  xmm3, [r8]
        vsubss  xmm3, xmm3, xmm1                ; the heading grows to the left
        vucomiss xmm3, xmm6
        jbe     .low
        vsubss  xmm3, xmm3, xmm7
.low:   vaddss  xmm4, xmm3, xmm6
        vucomiss xmm4, xmm0
        jae     .head
        vaddss  xmm3, xmm3, xmm7
.head:  vmovss  [r8], xmm3
        vucomiss xmm2, xmm0
        je      .keep                           ; no step up or down: the pitch stays what it is
        vmovss  xmm3, [r8 + 4]
        vsubss  xmm3, xmm3, xmm2
        vucomiss xmm3, xmm3
        jp      .keep
        KF      xmm1, 1.6                       ; the camera's limits where they make sense, as in gyro.c
        vsubss  xmm2, xmm0, xmm1
        vmovss  xmm4, [r8 - 0x20]
        vucomiss xmm0, xmm4
        jbe     .lo
        vucomiss xmm4, xmm2
        ja      .min
.lo:    KF      xmm4, -1.4
.min:   vmaxss  xmm3, xmm3, xmm4
        vmovss  xmm4, [r8 - 0x1C]
        vucomiss xmm4, xmm0
        jbe     .hi
        vucomiss xmm1, xmm4
        ja      .max
.hi:    KF      xmm4, 1.4
.max:   vminss  xmm3, xmm3, xmm4
        vmovss  [r8 + 4], xmm3
.keep:  mov     rax, [r8]
        mov     [rsi + LEFT], rax
        jmp     .out
.lost:  cmp     r10d, 2
        je      .out
        inc     dword [rsi + LOST + r10 * 4]
.out:   add     rsp, 16
        pop     rax
        cmp     dword [rbx + 0x5B0], 0
        jmp     $$ + (OL_BACK - CAVE)

; xmm0 = the difference of two headings -> how far they are apart. xmm5 to xmm7 as above.
.apart: vandps  xmm0, xmm0, xmm5
        vucomiss xmm0, xmm6
        jbe     .near
        vsubss  xmm0, xmm7, xmm0
        vandps  xmm0, xmm0, xmm5
.near:  ret
