#include "render/cutaway.h"

#include <windows.h>
#include <d3d9.h>

#include <MinHook.h>

#include <cmath>
#include <cstring>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"
#include "render/view_math.h"

namespace lhpvr::cutaway {
namespace {

// IDirect3DDevice9 vtable slots (d3d9.h declaration order)
constexpr int kSetClipPlane = 55;
constexpr int kSetRenderState = 57;
constexpr int kDrawPrimitive = 81;
constexpr int kDrawIndexedPrimitive = 82;

// Game build 660: the camera of the pass being drawn (TARGET_PROFILE "View/projection source").
constexpr uintptr_t kCurView = 0x010D46F0;
constexpr uintptr_t kCurViewProj = 0x010D4730;

using SetClipPlane_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, const float*);
using SetRenderState_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
using Draw_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using DrawIndexed_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
SetClipPlane_t g_setClipPlane = nullptr;
SetRenderState_t g_realSetRS = nullptr;
Draw_t g_realDraw = nullptr;
DrawIndexed_t g_realDrawIndexed = nullptr;

// Render thread only (the game draws from one thread).
bool g_frameOn = false;       // cutaway wanted this frame
float g_planeY = 0.0f;        // world height of the cut
float g_mainView[16];         // main camera view this frame
bool g_haveMain = false;
bool g_zWrite = true;         // game's ZWRITEENABLE (D3D default TRUE)
DWORD g_gameClip = 0;         // game's own CLIPPLANEENABLE
bool g_ourClip = false;       // we enabled plane 0
float g_lastVp[16], g_plane[4];
bool g_planeValid = false;
unsigned g_cut = 0, g_draws = 0;

bool ReadMatrix(uintptr_t addr, float* out) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(addr), 64);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool Near(const float* a, const float* b) {
    for (int k = 0; k < 16; ++k)
        if (std::fabs(a[k] - b[k]) > 1e-3f * (1.0f + std::fabs(b[k]))) return false;
    return true;
}

// Should this draw be cut, and with which clip-space plane?
bool WantCut() {
    if (!g_frameOn || !g_haveMain || !g_zWrite || g_gameClip) return false;
    float view[16], vp[16];
    if (!ReadMatrix(kCurView, view) || !Near(view, g_mainView)) return false;  // HUD / shadow / other camera
    if (!ReadMatrix(kCurViewProj, vp)) return false;
    if (!g_planeValid || memcmp(vp, g_lastVp, sizeof(vp)) != 0) {
        const float pw[4] = {0.0f, -1.0f, 0.0f, g_planeY};  // keep y <= cut
        g_planeValid = ClipPlaneFromWorld(vp, pw, g_plane);
        memcpy(g_lastVp, vp, sizeof(vp));
    }
    return g_planeValid;
}

void BeforeDraw(IDirect3DDevice9* d) {
    ++g_draws;
    if (WantCut()) {
        g_setClipPlane(d, 0, g_plane);
        if (!g_ourClip) g_realSetRS(d, D3DRS_CLIPPLANEENABLE, D3DCLIPPLANE0);
        g_ourClip = true;
        ++g_cut;
    } else if (g_ourClip) {
        g_realSetRS(d, D3DRS_CLIPPLANEENABLE, g_gameClip);
        g_ourClip = false;
    }
}

HRESULT STDMETHODCALLTYPE HookSetRS(IDirect3DDevice9* d, D3DRENDERSTATETYPE s, DWORD v) {
    if (s == D3DRS_ZWRITEENABLE) g_zWrite = v != 0;
    if (s == D3DRS_CLIPPLANEENABLE) {
        g_gameClip = v;
        g_ourClip = false;  // the game's value replaces ours
    }
    return g_realSetRS(d, s, v);
}

HRESULT STDMETHODCALLTYPE HookDraw(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT start, UINT count) {
    BeforeDraw(d);
    return g_realDraw(d, t, start, count);
}

HRESULT STDMETHODCALLTYPE HookDrawIndexed(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT base, UINT minIdx, UINT nv,
                                          UINT start, UINT count) {
    BeforeDraw(d);
    return g_realDrawIndexed(d, t, base, minIdx, nv, start, count);
}

bool Hook(IDirect3DDevice9* dev, int slot, void* detour, void** orig) {
    void* target = (*reinterpret_cast<void***>(dev))[slot];
    MH_STATUS s = MH_CreateHook(target, detour, orig);
    if (s == MH_OK) s = MH_EnableHook(target);
    return s == MH_OK;
}

IDirect3DDevice9* g_dev = nullptr;

}  // namespace

void Install(IDirect3DDevice9* dev) {
    if (g_realDraw || !entry::KnownBuild()) return;
    if (live_config::Get()->GetBool("diagnostics.recon")) {
        LOG_I("cutaway: off while diagnostics.recon hooks the draw calls");
        return;
    }
    g_dev = dev;
    g_setClipPlane = reinterpret_cast<SetClipPlane_t>((*reinterpret_cast<void***>(dev))[kSetClipPlane]);
    const bool ok = Hook(dev, kSetRenderState, reinterpret_cast<void*>(&HookSetRS), reinterpret_cast<void**>(&g_realSetRS)) &&
                    Hook(dev, kDrawPrimitive, reinterpret_cast<void*>(&HookDraw), reinterpret_cast<void**>(&g_realDraw)) &&
                    Hook(dev, kDrawIndexedPrimitive, reinterpret_cast<void*>(&HookDrawIndexed),
                         reinterpret_cast<void**>(&g_realDrawIndexed));
    if (ok) LOG_I("cutaway: draw hooks ready (flag render.occlusion_fade)");
    else LOG_E("cutaway: hooks failed - cutaway off");
}

void NoteMainView(const float view[16]) {
    if (g_haveMain) return;
    memcpy(g_mainView, view, sizeof(g_mainView));
    g_haveMain = true;
}

void OnPresent() {
    if (!g_realDraw) return;
    // never leave our plane on across Present (HUD, copies, next frame)
    if (g_ourClip && g_dev) {
        g_realSetRS(g_dev, D3DRS_CLIPPLANEENABLE, g_gameClip);
        g_ourClip = false;
    }
    g_haveMain = false;
    g_planeValid = false;
    const auto cfg = live_config::Get();
    float base = 0.0f;
    g_frameOn = cfg->GetBool("render.occlusion_fade") && tabletop::CutawayBase(base);
    g_planeY = base + static_cast<float>(cfg->GetFloat("render.cutaway_height"));
    static unsigned frames = 0;
    if (++frames % 600 == 0) {
        LOG_D("cutaway: last 600 frames: %u of %u draws cut at y=%.2f", g_cut, g_draws, g_planeY);
        g_cut = g_draws = 0;
    }
}

}  // namespace lhpvr::cutaway
