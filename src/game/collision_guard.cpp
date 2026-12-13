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

// diagnostics.fall_log (BUG-010): the crash's deleted bodies were far below the
// level (y about -89). This watches the physics step (exe+4FB220, one body group,
// thiscall, ret 0xC; bodies at [group+8] linked by +0x10, position at +0x70)
// and logs each body that drops below the level, with where it was first seen.
constexpr uintptr_t kGroupStepRva = 0x4FB220;
const unsigned char kGroupStepExpect[] = {0x83, 0xEC, 0x08, 0xD9, 0x44, 0x24, 0x10, 0x53, 0x55, 0x56, 0x33, 0xDB, 0x57};
using GroupStep_t = void(__fastcall*)(void* self, void* edx, void* a, void* b, void* c);
GroupStep_t g_realStep = nullptr;

struct Seen {
    uintptr_t body, vt;
    float x, y, z;
    bool logged, deep;
};
Seen g_seen[8192];
volatile LONG g_falls = 0;

Seen& Slot(uintptr_t body) {
    size_t i = (body >> 4) * 2654435761u % 8192;
    for (int k = 0; k < 64; ++k, i = (i + 1) % 8192)
        if (g_seen[i].body == body || g_seen[i].body == 0) return g_seen[i];
    return g_seen[(body >> 4) % 8192];  // full: overwrite
}

void WatchGroup(void* group) {
    __try {
        uintptr_t b = *reinterpret_cast<uintptr_t*>(reinterpret_cast<char*>(group) + 8);
        for (int n = 0; b && n < 4000; ++n) {
            const uintptr_t vt = *reinterpret_cast<uintptr_t*>(b);
            const float* pos = reinterpret_cast<const float*>(b + 0x70);
            Seen& e = Slot(b);
            if (!InImage(vt)) {  // a deleted body still in the group: the crash is next
                static LONG dead = 0;
                if (InterlockedIncrement(&dead) <= 10)
                    LOG_W("fall_log: group %p still holds deleted body %p", group, reinterpret_cast<void*>(b));
                break;
            }
            if (e.body != b || e.vt != vt) e = Seen{b, vt, pos[0], pos[1], pos[2], false, false};
            if (!e.deep && pos[1] < e.y - 60.0f) {
                e.deep = true;
                static LONG deep = 0;
                if (InterlockedIncrement(&deep) <= 50)
                    LOG_W("fall_log: body %p is 60+ below where it was, at (%.1f %.1f %.1f), sleep flags 0x%02X",
                          reinterpret_cast<void*>(b), pos[0], pos[1], pos[2], *reinterpret_cast<unsigned char*>(b + 0x80));
            }
            if (!e.logged && pos[1] < e.y - 20.0f) {
                e.logged = true;
                const LONG k = InterlockedIncrement(&g_falls);
                if (k <= 50)
                    LOG_W("fall_log: body %p (type %u, vt exe+%X) fell from (%.2f %.2f %.2f) to (%.2f %.2f %.2f) - %ld so far",
                          reinterpret_cast<void*>(b), *reinterpret_cast<unsigned char*>(b + 0x18),
                          static_cast<unsigned>(vt - g_lo), e.x, e.y, e.z, pos[0], pos[1], pos[2], k);
            }
            b = *reinterpret_cast<uintptr_t*>(b + 0x10);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void __fastcall HookGroupStep(void* self, void* edx, void* a, void* b, void* c) {
    WatchGroup(self);
    g_realStep(self, edx, a, b, c);
}

void InstallFallLog() {
    if (!live_config::Get()->GetBool("diagnostics.fall_log")) return;
    void* target = reinterpret_cast<void*>(g_lo + kGroupStepRva);
    if (memcmp(target, kGroupStepExpect, sizeof(kGroupStepExpect)) != 0) {
        LOG_W("fall_log: code at exe+%X is not what build 660 has - not installed", static_cast<unsigned>(kGroupStepRva));
        return;
    }
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookGroupStep), reinterpret_cast<void**>(&g_realStep));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s == MH_OK) LOG_I("fall_log: on (logs physics bodies that drop far below where they were)");
    else LOG_E("fall_log: hook failed (%d)", static_cast<int>(s));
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
    InstallFallLog();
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
