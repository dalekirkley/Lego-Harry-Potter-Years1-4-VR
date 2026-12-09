// Pass-through stubs for every d3d9.dll export we don't intercept.
// Each stub loads its ordinal into EAX and jumps to a dispatcher that resolves
// the real system function (once) and jumps to it with the caller's stack
// untouched, so the stub works for any signature and calling convention.
// Pattern adapted from fear-vr src/proxy32/proxy_exports.cpp (MIT).
#include <windows.h>

#include "core/system_d3d9.h"

#if !defined(_M_IX86)
#error "The d3d9 proxy must be built as 32-bit x86 (the game is 32-bit)."
#endif

namespace {
FARPROC g_resolved[64] = {};

void FatalMissing(unsigned ordinal) {
    wchar_t msg[256];
    wsprintfW(msg,
              L"LEGO HP VR: Windows' d3d9.dll is missing function #%u (error %lu).\n"
              L"Delete d3d9.dll from the game folder to play without the mod.",
              ordinal, lhpvr::SystemD3D9LoadError());
    MessageBoxW(nullptr, msg, L"LEGO HP VR", MB_ICONERROR);
    ExitProcess(1);
}
}  // namespace

extern "C" FARPROC __stdcall lhp_resolve(unsigned ordinal) {
    if (ordinal >= 64) FatalMissing(ordinal);
    FARPROC p = g_resolved[ordinal];
    if (!p) {
        p = lhpvr::SystemD3D9Ordinal(ordinal);
        if (!p) FatalMissing(ordinal);
        g_resolved[ordinal] = p;
    }
    return p;
}

extern "C" __declspec(naked) void lhp_dispatch() {
    __asm {
        pushad                 // save all registers; saved EAX lands at [esp+28]
        push eax               // ordinal
        call lhp_resolve       // stdcall: pops its argument
        mov [esp + 28], eax    // overwrite saved EAX with the target address
        popad
        jmp eax                // tail-jump: real function returns to the game
    }
}

#define LHP_STUB(n)                                   \
    extern "C" __declspec(naked) void lhp_stub_##n() { \
        __asm { mov eax, n }                          \
        __asm { jmp lhp_dispatch }                    \
    }

LHP_STUB(16) LHP_STUB(17) LHP_STUB(18) LHP_STUB(19) LHP_STUB(20) LHP_STUB(21)
LHP_STUB(22) LHP_STUB(23) LHP_STUB(24) LHP_STUB(25) LHP_STUB(26) LHP_STUB(27)
LHP_STUB(28) LHP_STUB(29) LHP_STUB(30) LHP_STUB(31) LHP_STUB(32) LHP_STUB(33)
LHP_STUB(34) LHP_STUB(35) LHP_STUB(36) LHP_STUB(38)
