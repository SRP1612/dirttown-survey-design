; Adapted from Dirt Town Mod Loader v4.0.6, Copyright (c) 2026 veilednet (MIT, ../vendor/LICENSE).
; Entry points the game's code jumps to (through 14-byte jumps placed next to the game, see kit.cpp PatchLight).
; They save what the game may still use, call the C++ side and go back to the game.
; Built with ml64 (MASM) together with kit.cpp.

EXTERN SurveyFrame:PROC     ; void (site): the spawner sheet and code mods' frame (kit_spawner.cpp)
EXTERN KitHudLate:PROC          ; void (site): the same when the debug overlay call was skipped (kit_spawner.cpp)
EXTERN g_modMouse:BYTE          ; a code mod's window has the mouse (ml_api.cpp)
EXTERN KitLightTick:PROC
PUBLIC g_kitHudNext, g_kitLateNext, g_kitMouseNext, g_kitLightSprings
PUBLIC KitHudThunkR12, KitHudLateThunkR12, KitMouseThunkBl, KitLightSprings
.data
g_kitHudNext    dq 0            ; what the main loop's HUD call called before
g_kitLateNext   dq 0            ; the main loop's call after the HUD, made with the debug overlay on or off
g_kitMouseNext  dq 0            ; the replaced mouse compare, run again on the stub page
g_kitLightSprings dq 0          ; the game's springs

.code
KitHudThunkR12 PROC
    sub     rsp, 48h
    mov     rax, qword ptr [rsp+48h+28h]
    mov     qword ptr [rsp+20h], rax
    call    qword ptr [g_kitHudNext]
    mov     qword ptr [rsp+38h], rax
    mov     rcx, r12
    call    SurveyFrame
    mov     rax, qword ptr [rsp+38h]
    add     rsp, 48h
    ret
KitHudThunkR12 ENDP

KitHudLateThunkR12 PROC
    sub     rsp, 38h
    call    qword ptr [g_kitLateNext]
    mov     qword ptr [rsp+28h], rax
    mov     rcx, r12
    call    KitHudLate
    mov     rax, qword ptr [rsp+28h]
    add     rsp, 38h
    ret
KitHudLateThunkR12 ENDP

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
