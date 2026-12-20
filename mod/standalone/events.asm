; Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
 ; Public 8bc760ee0dcf keeps the site in r14 and the mouse flag in bl.
EXTERN SurveyFrame:PROC
EXTERN KitHudLate:PROC
EXTERN g_modMouse:BYTE
EXTERN KitLightTick:PROC
PUBLIC g_kitHudNext, g_kitLateNext, g_kitMouseNext, g_kitLightSprings
PUBLIC KitHudThunkR14, KitHudLateThunkR14, KitMouseThunkBl, KitLightSprings
.data
g_kitHudNext    dq 0            ; what the main loop's HUD call called before
g_kitLateNext   dq 0            ; the main loop's call after the HUD, made with the debug overlay on or off
g_kitMouseNext  dq 0            ; the replaced mouse compare, run again on the stub page
g_kitLightSprings dq 0          ; the game's springs

.code
KitHudThunkR14 PROC
    sub     rsp, 48h
    mov     rax, qword ptr [rsp+48h+28h]
    mov     qword ptr [rsp+20h], rax
    call    qword ptr [g_kitHudNext]
    mov     qword ptr [rsp+38h], rax
    mov     rcx, r14
    call    SurveyFrame
    mov     rax, qword ptr [rsp+38h]
    add     rsp, 48h
    ret
KitHudThunkR14 ENDP

KitHudLateThunkR14 PROC
    sub     rsp, 38h
    call    qword ptr [g_kitLateNext]
    mov     qword ptr [rsp+28h], rax
    mov     rcx, r14
    call    KitHudLate
    mov     rax, qword ptr [rsp+28h]
    add     rsp, 38h
    ret
KitHudLateThunkR14 ENDP

KitMouseThunkBl PROC
    cmp     byte ptr [g_modMouse], 0
    je      @F
    mov     bl, 0
@@:
    jmp     qword ptr [g_kitMouseNext]
KitMouseThunkBl ENDP

; the springs' calls (rcx = site): the game's springs, then the code mods' tick
KitLightSprings PROC
    push    rcx
    sub     rsp, 20h
    call    qword ptr [g_kitLightSprings]
    mov     rcx, qword ptr [rsp+20h]
    call    KitLightTick
    add     rsp, 28h
    ret
KitLightSprings ENDP

END
