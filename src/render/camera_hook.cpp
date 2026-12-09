#include "render/camera_hook.h"

#include <windows.h>

#include <MinHook.h>

#include <atomic>
#include <cstring>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "render/view_math.h"

namespace lhpvr::camera_hook {
namespace {

// Game build 660. Address is fixed (no ASLR); the code bytes are checked
// before hooking so a different build or a failed decrypt can never be patched.
constexpr uintptr_t kBuildViewRva = 0x5368F0;  // 0x9368F0 - image base 0x400000
constexpr unsigned char kBuildViewSig[] = {0x83, 0xEC, 0x0C, 0x8B, 0x4C, 0x24, 0x14, 0xD9,
                                           0x41, 0x30, 0x8B, 0x44, 0x24, 0x10, 0xD9, 0xE0};

using BuildView_t = void(__cdecl*)(float* outView, const float* cameraWorld);
BuildView_t g_real = nullptr;
bool g_installed = false;

std::atomic<unsigned> g_calls{0}, g_callsLast{0};
const float* g_cams[8] = {};
std::atomic<unsigned> g_camCount{0}, g_camCountLast{0};

void NoteCamera(const float* cam) {
    unsigned n = g_camCount.load();
    for (unsigned i = 0; i < n && i < 8; ++i)
        if (g_cams[i] == cam) return;
    if (n < 8) g_cams[n] = cam;
    g_camCount = n + 1;
}

void __cdecl HookBuildView(float* outView, const float* cameraWorld) {
    g_real(outView, cameraWorld);
    ++g_calls;
    NoteCamera(cameraWorld);
    const auto cfg = live_config::Get();
    const float raise = static_cast<float>(cfg->GetFloat("camera.debug_raise"));
    if (raise != 0.0f) RaiseView(outView, raise);
}

}  // namespace

bool Install() {
    if (g_installed) return true;
    if (!live_config::Get()->GetBool("features.camera_hook")) {
        LOG_I("camera_hook: off (features.camera_hook = false)");
        return false;
    }
    if (!entry::KnownBuild()) {
        LOG_I("camera_hook: skipped (not a known game build - game-specific hooks need build 660)");
        return false;
    }
    auto* target = reinterpret_cast<unsigned char*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + kBuildViewRva);
    if (IsBadReadPtr(target, sizeof(kBuildViewSig)) || memcmp(target, kBuildViewSig, sizeof(kBuildViewSig)) != 0) {
        LOG_E("camera_hook: BuildView signature mismatch at %p - not hooking (different game build?)", target);
        return false;
    }
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookBuildView), reinterpret_cast<void**>(&g_real));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) {
        LOG_E("camera_hook: hook failed: %s", MH_StatusToString(s));
        return false;
    }
    g_installed = true;
    LOG_I("camera_hook: BuildView hooked at %p", target);
    return true;
}

bool Installed() { return g_installed; }
unsigned CallsLastFrame() { return g_callsLast; }
unsigned CamerasLastFrame() { return g_camCountLast; }

void OnPresent() {
    g_callsLast = g_calls.exchange(0);
    g_camCountLast = g_camCount.exchange(0);
    // Debug: log each time the per-frame camera pattern settles on a new value
    // (used to tell gameplay, cutscenes and menus apart).
    static unsigned shown = ~0u, candidate = ~0u, stable = 0;
    const unsigned key = (g_callsLast.load() << 8) | (g_camCountLast.load() & 0xFF);
    if (key == candidate) {
        if (++stable == 30 && key != shown) {
            shown = key;
            LOG_D("camera_hook: pattern now %u BuildView calls/frame, %u cameras", key >> 8, key & 0xFF);
        }
    } else {
        candidate = key;
        stable = 0;
    }
}

}  // namespace lhpvr::camera_hook
