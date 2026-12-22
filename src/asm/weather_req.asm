; Weather and Time of Day rows (vipatch.c world_rows.h): the game's own weather thread carries out the payload's requests.
; Site 0x14CB4D5 (`je 0x14CBC68`, 6 B, in the per-frame weather update 0x14CA510) -> jmp here + nop. The update has
; pushed its registers and aligned rsp (its own calls follow), so calls are fine here; the site is reached only by the
; branch at 0x14CA54B, at the start of the function, where no xmm value is live yet.
;   set      what the game does for "now, and keep it" (0x14CD020..0x14CD07E and 0x4C5ED87..0x4C5EDE1): drop a blend and a hold, load
;            the type (0x14C3AA0), current = next = pinned = type. Under the script command lock, and only while the
;            pin is still the one the payload saw and no scripted transition runs, so a mission never loses its weather.
;   release  pin = -1 if it is still ours: the next update takes the weather from the season's schedule again.
;   time     the game's clock setter 0x5259190 (hour, 0, 0) under the clock lock.
; nasm -f bin -o weather_req.bin weather_req.asm
BITS 64
%define CAVE     0xE818400
%define TAKEN    WR_JE_TAKEN
%define BACK     WR_JE_NEXT
%define LOCK_    GAME_LOCK        ; the game's critical section stubs
%define UNLOCK_  GAME_UNLOCK
%define SETTYPE  WR_SETTYPE       ; (type, 0)
%define SETCLOCK WR_SETCLOCK      ; (hour, minute, second)
%define SCRIPTCS WR_SCRIPTCS
%define CLOCKCS  WR_CLOCKCS
%define NTYPES   WX_TYPES
%define CUR      WR_CUR           ; +4 next
%define SNAP     WR_SNAP          ; u8
%define TARGET   WF_TARGET        ; +4 f32 total ms, +8 f32 ms left, +0xC f32 progress
%define CMD      WR_CMD
%define FLAGS    WR_FLAGS         ; u16
%define RELPEND  WR_RELPEND       ; u8
%define HOLD     WF_HOLD
%define PIN      WF_PINNED
%define BLEND    WR_BLEND         ; {from, to} types, f32 at, f32 length, f32 time
%define S        0xE818600         ; struct wr_box, world_rows.h
%define S_WX     S+0x00            ; u32 1 = set, 2 = release, 0 = done
%define S_TYPE   S+0x04
%define S_EXPECT S+0x08            ; the pin the payload saw
%define S_OWNED  S+0x0C            ; u32 type + 1 we pinned, 0 = none
%define S_TIME   S+0x10            ; u32 hour + 1, 0 = done
%define S_SETS   S+0x14
%define S_REFUSED S+0x18
org CAVE
%define R(a) rel $$ + ((a) - CAVE)
%define T(a) $$ + (a) - CAVE

        pushfq
        push    rax
        push    rcx
        push    rdx
        push    rsi
        push    rdi
        push    r8
        push    r9
        push    r10
        push    r11
        push    rbx
        push    r12
        xor     r12d, r12d
        mov     ebx, [R(S_WX)]
        test    ebx, ebx
        jz      .time
        lea     rdi, [R(SCRIPTCS)]
        call    T(LOCK_)
        mov     eax, [R(PIN)]
        cmp     ebx, 1
        jne     .release
        mov     ebx, [R(S_TYPE)]
        cmp     eax, [R(S_EXPECT)]
        jne     .refuse
        cmp     dword [R(TARGET)], -1
        jne     .refuse
        cmp     ebx, [R(NTYPES)]
        jae     .refuse
        mov     [R(CMD)], r12d
        mov     [R(RELPEND)], r12b
        mov     qword [R(BLEND)], -1
        mov     [R(BLEND+8)], r12
        mov     [R(BLEND+16)], r12d
        mov     [R(HOLD)], r12d
        mov     edi, ebx
        xor     esi, esi
        call    T(SETTYPE)
        mov     [R(CUR)], ebx
        mov     [R(CUR+4)], ebx
        mov     [R(PIN)], ebx
        mov     [R(TARGET+12)], r12d
        mov     [R(TARGET+4)], r12
        mov     word [R(FLAGS)], 0x100
        mov     byte [R(SNAP)], 1
        inc     ebx
        mov     [R(S_OWNED)], ebx
        inc     dword [R(S_SETS)]
        jmp     .done
.refuse:
        inc     dword [R(S_REFUSED)]
        jmp     .done
.release:
        inc     eax
        cmp     eax, [R(S_OWNED)]
        jne     .drop
        mov     dword [R(PIN)], -1
.drop:  mov     [R(S_OWNED)], r12d
.done:  mov     [R(S_WX)], r12d
        lea     rdi, [R(SCRIPTCS)]
        call    T(UNLOCK_)
.time:  mov     ebx, [R(S_TIME)]
        test    ebx, ebx
        jz      .out
        mov     [R(S_TIME)], r12d
        dec     ebx
        lea     rdi, [R(CLOCKCS)]
        call    T(LOCK_)
        mov     edi, ebx
        xor     esi, esi
        xor     edx, edx
        call    T(SETCLOCK)
        lea     rdi, [R(CLOCKCS)]
        call    T(UNLOCK_)
.out:   pop     r12
        pop     rbx
        pop     r11
        pop     r10
        pop     r9
        pop     r8
        pop     rdi
        pop     rsi
        pop     rdx
        pop     rcx
        pop     rax
        popfq
        je      T(TAKEN)
        jmp     T(BACK)
