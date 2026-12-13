#include "render/motion_blur.h"

#include <windows.h>

#include <MinHook.h>

#include <atomic>
#include <cmath>
#include <cstring>

#include "core/config.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"
#include "vr/xr_bridge.h"

namespace lhpvr::motion_blur {
namespace {

constexpr int kSetVertexShaderConstantF = 94;  // IDirect3DDevice9 vtable slot
constexpr UINT kPrevViewReg = 64;              // prevView = c64..c66 (recon dump, build 660)
constexpr float kEps = 2e-3f;

using SetVSConstF_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, const float*, UINT);
SetVSConstF_t g_real = nullptr;
std::atomic<Tap> g_tap{nullptr};

// Main camera view, row-major: this frame (being drawn) and the previous one.
float g_viewThis[16], g_viewPrev[16];
bool g_haveThis = false, g_havePrev = false;
unsigned g_replaced = 0, g_replacedTotal = 0, g_uploads = 0;  // uploads: any write covering prevView

// Shader constants hold the view transposed; prevView keeps 3 rows (columns 0..2 of the view).
bool MatchesTransposed(const float* rows, const float* view) {
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c)
            if (std::fabs(rows[r * 4 + c] - view[c * 4 + r]) > kEps) return false;
    return true;
}

void WriteTransposed(float* rows, const float* view) {
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c) rows[r * 4 + c] = view[c * 4 + r];
}

HRESULT STDMETHODCALLTYPE HookSetVSConstF(IDirect3DDevice9* d, UINT start, const float* data, UINT count) {
    if (const Tap tap = g_tap.load()) tap(start, data, count);
    if (data && start <= kPrevViewReg && start + count >= kPrevViewReg + 3) ++g_uploads;
    if (data && g_haveThis && g_havePrev && start <= kPrevViewReg && start + count >= kPrevViewReg + 3 &&
        // whenever the headset is in use, not only on the table: the cutscene
        // screen showed the game's blur as ghosting (PLAYTEST-4g)
        (tabletop::Active() || xr_bridge::HostConnected()) && live_config::Get()->GetBool("render.no_motion_blur")) {
        const float* rows = data + (kPrevViewReg - start) * 4;
        if (MatchesTransposed(rows, g_viewPrev) && !MatchesTransposed(rows, g_viewThis)) {
            float copy[64 * 4];
            if (count <= 64) {
                memcpy(copy, data, count * 16);
                WriteTransposed(copy + (kPrevViewReg - start) * 4, g_viewThis);
                ++g_replaced;
                return g_real(d, start, copy, count);
            }
        }
    }
    return g_real(d, start, data, count);
}

}  // namespace

void Install(IDirect3DDevice9* dev) {
    if (g_real) return;
    void* target = (*reinterpret_cast<void***>(dev))[kSetVertexShaderConstantF];
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookSetVSConstF), reinterpret_cast<void**>(&g_real));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s == MH_OK) LOG_I("motion_blur: SetVertexShaderConstantF hooked (prevView fix, flag render.no_motion_blur)");
    else LOG_E("motion_blur: hook failed: %s", MH_StatusToString(s));
}

void NoteMainView(const float view[16]) {
    if (g_haveThis) return;  // first main camera of the frame only
    memcpy(g_viewThis, view, sizeof(g_viewThis));
    g_haveThis = true;
}

void OnPresent() {
    if (g_haveThis) {
        memcpy(g_viewPrev, g_viewThis, sizeof(g_viewPrev));
        g_havePrev = true;
    }
    g_haveThis = false;
    g_replacedTotal += g_replaced;
    g_replaced = 0;
    static unsigned frames = 0;
    if (++frames % 600 == 0) {
        if (g_replacedTotal || g_uploads)
            LOG_I("motion_blur: last 600 frames: %u prevView uploads, %u replaced", g_uploads, g_replacedTotal);
        g_replacedTotal = 0;
        g_uploads = 0;
    }
}

void SetTap(Tap tap) { g_tap = tap; }

}  // namespace lhpvr::motion_blur
