#include "game/collision_guard.h"

#include <windows.h>

#include <MinHook.h>

#include <cstring>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"

namespace lhpvr::collision_guard {
namespace {

constexpr uintptr_t kUpdateRva = 0x4F3FB0;  // collision node update (vtable C85F9C slot 4), thiscall, ret 0xC
// first bytes: push ebp; mov ebp,esp; and esp,-16; sub esp,0xD4; push ebx; push esi; push edi
const unsigned char kExpect[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x81, 0xEC, 0xD4, 0x00, 0x00, 0x00, 0x53, 0x56, 0x57};

using Update_t = void(__fastcall*)(void* self, void* edx, void* a, void* b, void* c);
Update_t g_real = nullptr;
uintptr_t g_lo = 0, g_hi = 0;  // the game exe's image
volatile LONG g_skipped = 0;

bool InImage(uintptr_t p) { return p >= g_lo && p < g_hi; }

// A live game object's first field is its vtable (inside the exe) and the
// method the update calls (slot 0x44/4) is code inside the exe too.
bool ShapeAlive(void* self) {
    __try {
        const uintptr_t shape = *reinterpret_cast<uintptr_t*>(reinterpret_cast<char*>(self) + 0x10);
        if (!shape) return false;
        const uintptr_t vt = *reinterpret_cast<uintptr_t*>(shape);
        if (!InImage(vt)) return false;
        return InImage(reinterpret_cast<uintptr_t*>(vt)[0x44 / 4]);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void __fastcall HookUpdate(void* self, void* edx, void* a, void* b, void* c) {
    if (!ShapeAlive(self)) {
        const LONG n = InterlockedIncrement(&g_skipped);
        if (n <= 20 || n % 1000 == 0)
            LOG_W("collision_guard: skipped a collision update whose shape was already deleted (object %p, %ld so far)",
                  self, n);
        return;
    }
    g_real(self, edx, a, b, c);
}

}  // namespace

bool Install() {
    if (!live_config::Get()->GetBool("game.collision_guard")) {
        LOG_I("collision_guard: off (game.collision_guard = false)");
        return false;
    }
    if (!entry::KnownBuild()) {
        LOG_I("collision_guard: skipped (not game build 660)");
        return false;
    }
    const HMODULE exe = GetModuleHandleW(nullptr);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(exe);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(reinterpret_cast<const char*>(exe) + dos->e_lfanew);
    g_lo = reinterpret_cast<uintptr_t>(exe);
    g_hi = g_lo + nt->OptionalHeader.SizeOfImage;
    void* target = reinterpret_cast<void*>(g_lo + kUpdateRva);
    if (memcmp(target, kExpect, sizeof(kExpect)) != 0) {
        LOG_W("collision_guard: code at exe+%X is not what build 660 has - not installed", static_cast<unsigned>(kUpdateRva));
        return false;
    }
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookUpdate), reinterpret_cast<void**>(&g_real));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) {
        LOG_E("collision_guard: hook failed (%d)", static_cast<int>(s));
        return false;
    }
    LOG_I("collision_guard: on (collision updates check their shape is still alive)");
    return true;
}

}  // namespace lhpvr::collision_guard
