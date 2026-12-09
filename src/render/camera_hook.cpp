#include "render/camera_hook.h"

#include <windows.h>

#include <MinHook.h>

#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"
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

// One-frame diagnostic dump, armed by the trigger file `lhpvr_camdump` in the
// game folder: logs every BuildView call of the next frame (caller chain,
// camera record address, camera position and axes).
struct DumpEntry {
    void* stack[4];
    unsigned short frames;
    const float* cam;
    float world[16];
    float proj0, proj5;
};
std::atomic<bool> g_dumpArmed{false}, g_dumpActive{false};
DumpEntry g_dump[64];
std::atomic<unsigned> g_dumpCount{0};

void RecordDump(const float* cameraWorld) {
    const unsigned i = g_dumpCount.fetch_add(1);
    if (i >= 64) return;
    DumpEntry& e = g_dump[i];
    e.frames = CaptureStackBackTrace(1, 4, e.stack, nullptr);
    e.cam = cameraWorld;
    memcpy(e.world, cameraWorld, sizeof(e.world));
    const float* proj = reinterpret_cast<const float*>(0x010D47B0);  // current projection global (build 660)
    e.proj0 = proj[0];
    e.proj5 = proj[5];
}

// Main scene camera: the first non-local camera of each frame.
SRWLOCK g_mainLock = SRWLOCK_INIT;
float g_mainThisFrame[16], g_mainLast[16];
bool g_haveMainThisFrame = false, g_haveMainLast = false;

void __cdecl HookBuildView(float* outView, const float* cameraWorld) {
    ++g_calls;
    NoteCamera(cameraWorld);
    if (g_dumpActive) RecordDump(cameraWorld);
    const bool local = IsLocalCamera(cameraWorld);
    if (!g_haveMainThisFrame && !local) {
        memcpy(g_mainThisFrame, cameraWorld, sizeof(g_mainThisFrame));
        g_haveMainThisFrame = true;
    }
    if (!local && tabletop::Active()) {
        float replaced[16];
        tabletop::Replace(cameraWorld, g_mainThisFrame, replaced);
        g_real(outView, replaced);
    } else {
        g_real(outView, cameraWorld);
    }
    const auto cfg = live_config::Get();
    const float raise = static_cast<float>(cfg->GetFloat("camera.debug_raise"));
    if (raise != 0.0f && !local) RaiseView(outView, raise);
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

bool MainCameraWorld(float out[16]) {
    AcquireSRWLockShared(&g_mainLock);
    const bool ok = g_haveMainLast;
    if (ok) memcpy(out, g_mainLast, sizeof(g_mainLast));
    ReleaseSRWLockShared(&g_mainLock);
    return ok;
}

void FlushDump() {
    const unsigned n = g_dumpCount.load() < 64 ? g_dumpCount.load() : 64;
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    LOG_I("camdump: %u BuildView calls this frame (exe base %p)", g_dumpCount.load(), reinterpret_cast<void*>(base));
    for (unsigned i = 0; i < n; ++i) {
        const DumpEntry& e = g_dump[i];
        char chain[128] = {};
        int len = 0;
        for (unsigned f = 0; f < e.frames && len < 100; ++f)
            len += snprintf(chain + len, sizeof(chain) - len, "%s%p", f ? "<" : "", e.stack[f]);
        const float* w = e.world;
        LOG_I("camdump %2u cam=%p pos=(%.2f %.2f %.2f) fwd=(%.2f %.2f %.2f) up=(%.2f %.2f %.2f) proj=(%.3f %.3f) from %s",
              i, e.cam, w[12], w[13], w[14], w[8], w[9], w[10], w[4], w[5], w[6], e.proj0, e.proj5, chain);
    }
}

void PollDumpTrigger() {
    static DWORD lastPoll = 0;
    const DWORD now = GetTickCount();
    if (now - lastPoll < 250) return;
    lastPoll = now;
    const std::wstring path = entry::ModDir() + L"\\lhpvr_camdump";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(path.c_str());
    g_dumpArmed = true;
}

void OnPresent() {
    // dump state machine: armed -> active for one full frame -> flushed
    if (g_dumpActive) {
        g_dumpActive = false;
        FlushDump();
    } else if (g_dumpArmed) {
        g_dumpArmed = false;
        g_dumpCount = 0;
        g_dumpActive = true;
    } else {
        PollDumpTrigger();
    }
    {
        AcquireSRWLockExclusive(&g_mainLock);
        g_haveMainLast = g_haveMainThisFrame;
        if (g_haveMainThisFrame) memcpy(g_mainLast, g_mainThisFrame, sizeof(g_mainLast));
        g_haveMainThisFrame = false;
        ReleaseSRWLockExclusive(&g_mainLock);
    }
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
