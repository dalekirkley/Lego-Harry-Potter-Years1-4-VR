// hud.panel (Stage 8, D-035): the game paints its 2D HUD (hearts, studs,
// counters, "Press F2 to start", the hub's progress panel) straight onto each
// eye's picture with one sprite vertex shader (vs_3_0, constants kTint and
// uvOffset01, no camera; frame dumps 2026-12-13). In the headset that sits at
// the same spot in both eyes - infinitely far, stuck to your head, cut off at
// the lens edges.
// With the flag, while the headset view is on (stereo):
//   - left-eye frames: those draws go into a transparent 1920x1080 picture of
//     our own instead (premultiplied alpha: separate alpha blend ONE /
//     INVSRCALPHA, all four channels written);
//   - right-eye frames: the draws are skipped;
//   - after each published eye pair (the GPU has finished it) the picture is
//     handed to the headset host via shared memory "Local\LegoHPVR_HUD"
//     (two D3D9Ex shared textures, alternating). The host shows it on a panel
//     that follows your gaze (host patch 0009).
// Flat screen (menus, cutscenes, loading) is untouched: there the HUD stays
// in the flat picture. Live: switching the flag off brings the old HUD back.
// Needs the D3D9Ex device (vr.d3d9ex). Not with diagnostics.recon (same hooks).
#include "render/hud_panel.h"

#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "MinHook.h"
#include "core/config.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"
#include "render/target_ring.h"


namespace lhpvr::hud_panel {
namespace {

// Shared with the host (patch 0009 has the same layout).
struct HudShare {
    uint32_t magic;    // 'LHUD'
    uint32_t version;  // 1
    uint64_t handle[2];
    uint32_t width, height;
    volatile LONG published;      // buffer with the newest finished HUD, -1 none
    volatile LONG visible;        // 1 = show the panel
    volatile LONG64 generation;   // +1 per published HUD picture
    float distance, panelWidth, drop;  // metres: how far, how wide, how far below eye height
    uint32_t reserved[8];
};
constexpr uint32_t kMagic = 0x4455484C;
constexpr UINT kW = 1920, kH = 1080;

using CreateVS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**);
using SetVS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DVertexShader9*);
using SetRT_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DSurface9*);
using SetRS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
using SetVP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const D3DVIEWPORT9*);
using DP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using DIP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
using DPUP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, const void*, UINT);
using DIPUP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT, UINT, const void*,
                                            D3DFORMAT, const void*, UINT);
CreateVS_t g_createVS = nullptr;
SetVS_t g_setVS = nullptr;
SetRT_t g_setRT = nullptr;
SetRS_t g_setRS = nullptr;
SetVP_t g_setVP = nullptr;
DP_t g_dp = nullptr;
DIP_t g_dip = nullptr;
DPUP_t g_dpup = nullptr;
DIPUP_t g_dipup = nullptr;

bool g_on = false;
bool g_dipHooked = false;  // DrawIndexedPrimitive is ours (target_ring then rides on it)
bool g_flag = true;  // hud.panel, read once per frame
bool g_show = true;  // hud.panel_show (BUG-019 test: capture the HUD but do not show the panel)
IDirect3DDevice9* g_dev = nullptr;
HudShare* g_share = nullptr;
IDirect3DTexture9* g_tex[2] = {};
IDirect3DSurface9* g_surf[2] = {};
IDirect3DSurface9* g_scratch = nullptr;  // right-eye HUD goes here (never shown): both eyes do the same work (BUG-019)
bool g_rightScratch = true;              // hud.panel_right_eye_draw
int g_write = 0;

// the game's HUD sprite shaders (up to 8 objects)
IDirect3DVertexShader9* g_hudVS[8] = {};
int g_hudVSCount = 0;
IDirect3DVertexShader9* g_curVS = nullptr;

// what the game has set (restored after our redirect)
IDirect3DSurface9* g_gameRT0 = nullptr;  // not AddRef'd: compared/re-set only during the frame
D3DVIEWPORT9 g_gameVP{};
bool g_haveVP = false;
DWORD g_gameRS[4] = {0xF, FALSE, D3DBLEND_ONE, D3DBLEND_ZERO};
const D3DRENDERSTATETYPE kForced[4] = {D3DRS_COLORWRITEENABLE, D3DRS_SEPARATEALPHABLENDENABLE, D3DRS_SRCBLENDALPHA,
                                       D3DRS_DESTBLENDALPHA};
const DWORD kForcedValue[4] = {0xF, TRUE, D3DBLEND_ONE, D3DBLEND_INVSRCALPHA};

bool g_redirected = false;   // our picture is bound right now
bool g_captured = false;     // this left-eye frame drew HUD into our picture
bool g_pending = false;      // a captured picture waits for its pair to be published
int g_pendingBuf = 0;
bool g_skipping = false;     // right-eye frame: HUD draws skipped
long g_draws = 0, g_skipped = 0;
IDirect3DSurface9* g_back = nullptr;  // back buffer, refreshed each Present (not AddRef'd)

bool IsHudShader(const DWORD* code) {
    // Bytecode ends with 0x0000FFFF; scan for the constant table's names.
    size_t n = 0;
    while (n < 4096 && code[n] != 0x0000FFFF) ++n;
    const char* b = reinterpret_cast<const char*>(code);
    const size_t len = n * 4;
    auto has = [&](const char* s) {
        const size_t m = std::strlen(s);
        for (size_t i = 0; i + m <= len; ++i)
            if (std::memcmp(b + i, s, m) == 0) return true;
        return false;
    };
    return has("kTint") && has("uvOffset01") && !has("viewProj") && !has("world");
}

bool ForcedIndex(D3DRENDERSTATETYPE s, int& i) {
    for (i = 0; i < 4; ++i)
        if (kForced[i] == s) return true;
    return false;
}

void EndRedirect() {
    if (!g_redirected) return;
    g_redirected = false;
    if (g_gameRT0) g_setRT(g_dev, 0, g_gameRT0);
    if (g_haveVP) g_setVP(g_dev, &g_gameVP);
    for (int i = 0; i < 4; ++i) g_setRS(g_dev, kForced[i], g_gameRS[i]);
}

void BeginRedirect(bool scratch) {
    g_redirected = true;
    g_setRT(g_dev, 0, scratch ? g_scratch : g_surf[g_write]);  // also sets the viewport to the whole picture
    if (scratch) {
        g_dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0x00000000, 1.0F, 0);
    } else {
        if (!g_captured) g_dev->Clear(0, nullptr, D3DCLEAR_TARGET, 0x00000000, 1.0F, 0);
        g_captured = true;
    }
    for (int i = 0; i < 4; ++i) g_setRS(g_dev, kForced[i], kForcedValue[i]);
}

// true: the draw is the HUD and was handled (drawn into our picture or skipped)
enum class Hud { NotHud, Draw, Scratch, Skip };
Hud Classify() {
    if (!g_on || !g_curVS || !g_back || g_gameRT0 != g_back) return Hud::NotHud;
    bool hud = false;
    for (int i = 0; i < g_hudVSCount && !hud; ++i) hud = g_hudVS[i] == g_curVS;
    if (!hud) return Hud::NotHud;
    if (!g_flag) return Hud::NotHud;
    const int eye = tabletop::FrameEye();
    if (eye < 0) return Hud::NotHud;  // flat screen: the HUD stays in the picture
    if (eye == 0) return Hud::Draw;
    return g_rightScratch && g_scratch ? Hud::Scratch : Hud::Skip;
}

template <typename F>
HRESULT Route(const char* kind, UINT prims, F draw) {
    const Hud route = Classify();
    target_ring::NoteHudDraw(kind, prims, static_cast<int>(route));
    switch (route) {
        case Hud::NotHud:
            if (g_redirected) EndRedirect();
            return draw();
        case Hud::Skip:
            ++g_skipped;
            return D3D_OK;
        case Hud::Scratch:
            if (!g_redirected) BeginRedirect(true);
            ++g_skipped;
            return draw();
        case Hud::Draw:
        default:
            if (!g_redirected) BeginRedirect(false);
            ++g_draws;
            return draw();
    }
}

HRESULT STDMETHODCALLTYPE HCreateVS(IDirect3DDevice9* d, const DWORD* code, IDirect3DVertexShader9** vs) {
    const HRESULT hr = g_createVS(d, code, vs);
    if (SUCCEEDED(hr) && vs) NoteVertexShader(code, *vs);
    return hr;
}
HRESULT STDMETHODCALLTYPE HSetVS(IDirect3DDevice9* d, IDirect3DVertexShader9* vs) {
    g_curVS = vs;
    return g_setVS(d, vs);
}
HRESULT STDMETHODCALLTYPE HSetRT(IDirect3DDevice9* d, DWORD i, IDirect3DSurface9* s) {
    if (i != 0) return g_setRT(d, i, s);
    g_gameRT0 = s;
    g_haveVP = false;  // the device resets the viewport with RT0
    if (g_redirected) {
        if (s == g_back) return D3D_OK;  // still the HUD phase: stay on our picture
        EndRedirect();
    }
    return g_setRT(d, i, s);
}
HRESULT STDMETHODCALLTYPE HSetRS(IDirect3DDevice9* d, D3DRENDERSTATETYPE s, DWORD v) {
    int i;
    if (ForcedIndex(s, i)) {
        g_gameRS[i] = v;
        if (g_redirected) return D3D_OK;
    }
    return g_setRS(d, s, v);
}
HRESULT STDMETHODCALLTYPE HSetVP(IDirect3DDevice9* d, const D3DVIEWPORT9* vp) {
    if (vp) g_gameVP = *vp, g_haveVP = true;
    if (g_redirected && vp && g_back) {  // the game's back-buffer viewport, scaled to our picture
        D3DSURFACE_DESC bd{};
        g_back->GetDesc(&bd);
        D3DVIEWPORT9 v = *vp;
        v.X = vp->X * kW / bd.Width, v.Width = vp->Width * kW / bd.Width;
        v.Y = vp->Y * kH / bd.Height, v.Height = vp->Height * kH / bd.Height;
        return g_setVP(d, &v);
    }
    return g_setVP(d, vp);
}
HRESULT STDMETHODCALLTYPE HDP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT s, UINT c) {
    return Route("DP", c, [&] { return g_dp(d, t, s, c); });
}
HRESULT STDMETHODCALLTYPE HDIP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT si, UINT c) {
    target_ring::BeforeIndexedDraw(d, c);  // BUG-018: the spell-target ring at its target's depth
    const HRESULT hr = Route("DIP", c, [&] { return g_dip(d, t, b, mi, nv, si, c); });
    target_ring::AfterIndexedDraw(d);
    return hr;
}
HRESULT STDMETHODCALLTYPE HDPUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT c, const void* p, UINT st) {
    return Route("DPUP", c, [&] { return g_dpup(d, t, c, p, st); });
}
HRESULT STDMETHODCALLTYPE HDIPUP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT mi, UINT nv, UINT c, const void* ix,
                                 D3DFORMAT f, const void* v, UINT st) {
    return Route("DIPUP", c, [&] { return g_dipup(d, t, mi, nv, c, ix, f, v, st); });
}

bool Hook(void** vt, int slot, void* detour, void** orig) {
    return MH_CreateHook(vt[slot], detour, orig) == MH_OK && MH_EnableHook(vt[slot]) == MH_OK;
}

}  // namespace

bool OwnsIndexedDraw() { return g_dipHooked; }

void NoteVertexShader(const unsigned long* code, IDirect3DVertexShader9* vs) {
    if (!vs || !code || !IsHudShader(reinterpret_cast<const DWORD*>(code))) return;
    for (int i = 0; i < g_hudVSCount; ++i)
        if (g_hudVS[i] == vs) return;
    if (g_hudVSCount < 8) {
        g_hudVS[g_hudVSCount++] = vs;  // the game keeps these for its whole run
        LOG_I("hud_panel: the game's HUD sprite shader found (%d)", g_hudVSCount);
    }
}

void Install(IDirect3DDevice9* dev, bool deviceIsEx, bool reconInstalled) {
    if (!deviceIsEx) {
        LOG_I("hud_panel: off - needs the D3D9Ex device (vr.d3d9ex)");
        return;
    }
    if (reconInstalled) {
        LOG_I("hud_panel: off - diagnostics.recon uses the same device hooks");
        return;
    }
    g_dev = dev;
    HANDLE map = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(HudShare),
                                    L"Local\\LegoHPVR_HUD");
    if (map) g_share = static_cast<HudShare*>(MapViewOfFile(map, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HudShare)));
    if (!g_share) {
        LOG_E("hud_panel: no shared memory for the host (%lu)", GetLastError());
        return;
    }
    std::memset(g_share, 0, sizeof(HudShare));
    for (int i = 0; i < 2; ++i) {
        HANDLE h = nullptr;
        if (FAILED(dev->CreateTexture(kW, kH, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &g_tex[i], &h)) ||
            FAILED(g_tex[i]->GetSurfaceLevel(0, &g_surf[i]))) {
            LOG_E("hud_panel: could not make the shared HUD picture");
            return;
        }
        g_share->handle[i] = reinterpret_cast<uintptr_t>(h);
    }
    if (FAILED(dev->CreateRenderTarget(kW, kH, D3DFMT_A8R8G8B8, D3DMULTISAMPLE_NONE, 0, FALSE, &g_scratch, nullptr)))
        g_scratch = nullptr;  // then the right eye skips the HUD as before
    const auto cfg = live_config::Get();
    g_share->width = kW, g_share->height = kH;
    g_share->published = -1;
    g_share->distance = static_cast<float>(cfg->GetFloat("hud.panel_distance"));
    g_share->panelWidth = static_cast<float>(cfg->GetFloat("hud.panel_width"));
    g_share->drop = static_cast<float>(cfg->GetFloat("hud.panel_drop"));
    g_share->version = 1;
    MemoryBarrier();
    g_share->magic = kMagic;

    void** vt = *reinterpret_cast<void***>(dev);
    int n = 0;
    // CreateVertexShader: ours, or the stutter probe's (it forwards to NoteVertexShader)
    const bool ownCreate = Hook(vt, 91, reinterpret_cast<void*>(&HCreateVS), reinterpret_cast<void**>(&g_createVS));
    n += Hook(vt, 92, reinterpret_cast<void*>(&HSetVS), reinterpret_cast<void**>(&g_setVS));
    n += Hook(vt, 37, reinterpret_cast<void*>(&HSetRT), reinterpret_cast<void**>(&g_setRT));
    n += Hook(vt, 57, reinterpret_cast<void*>(&HSetRS), reinterpret_cast<void**>(&g_setRS));
    n += Hook(vt, 47, reinterpret_cast<void*>(&HSetVP), reinterpret_cast<void**>(&g_setVP));
    n += Hook(vt, 81, reinterpret_cast<void*>(&HDP), reinterpret_cast<void**>(&g_dp));
    g_dipHooked = Hook(vt, 82, reinterpret_cast<void*>(&HDIP), reinterpret_cast<void**>(&g_dip));
    n += g_dipHooked;
    n += Hook(vt, 83, reinterpret_cast<void*>(&HDPUP), reinterpret_cast<void**>(&g_dpup));
    n += Hook(vt, 84, reinterpret_cast<void*>(&HDIPUP), reinterpret_cast<void**>(&g_dipup));
    g_on = n == 8;
    if (g_on)
        LOG_I("hud_panel: on - the 2D HUD goes on a panel in the room while the headset view is on (hud.panel, live); new shaders seen via %s",
              ownCreate ? "its own hook" : "the stutter probe");
    else
        LOG_E("hud_panel: only %d of 8 device hooks - off", n);
}

void OnPresentStart() {
    if (g_on) EndRedirect();
}

void OnPresent() {
    if (!g_on) return;
    EndRedirect();
    g_flag = live_config::Get()->GetBool("hud.panel");
    g_rightScratch = live_config::Get()->GetBool("hud.panel_right_eye_draw");
    const auto cfg = live_config::Get();
    g_show = cfg->GetBool("hud.panel_show");
    g_share->distance = static_cast<float>(cfg->GetFloat("hud.panel_distance"));  // the headset program reads these every frame
    g_share->panelWidth = static_cast<float>(cfg->GetFloat("hud.panel_width"));
    g_share->drop = static_cast<float>(cfg->GetFloat("hud.panel_drop"));
    const int eye = tabletop::FrameEye();  // the eye of the frame just finished
    if (eye == 0) {
        if (g_captured) g_pending = true, g_pendingBuf = g_write;
    } else if (eye == 1) {
        // xr_bridge has just published this pair, waiting for the GPU: the
        // left eye's HUD picture is finished too
        if (g_pending) {
            g_share->published = g_pendingBuf;
            InterlockedIncrement64(&g_share->generation);
            g_write ^= 1;
        }
        g_share->visible = g_pending && g_show ? 1 : 0;
        g_pending = false;
    } else {
        g_share->visible = 0;
        g_pending = false;
    }
    g_captured = false;
    static DWORD logTick = 0;
    const DWORD t = GetTickCount();
    if (t - logTick >= 10000) {
        logTick = t;
        LOG_I("hud_panel: last 10 s %ld HUD draws on the panel, %ld right eye (%s), %d HUD shaders known, panel %s",
              g_draws, g_skipped, g_rightScratch && g_scratch ? "drawn unseen" : "skipped", g_hudVSCount, g_share->visible ? "shown" : "hidden");
        g_draws = g_skipped = 0;
    }
    // developer check: lhpvr_hudshot -> lhpvr_hud.bmp (the newest HUD picture, 32-bit with alpha)
    static DWORD shotTick = 0;
    if (t - shotTick >= 500 && g_share->published >= 0) {
        shotTick = t;
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (wchar_t* sl = wcsrchr(path, L'\\')) {
            wcscpy_s(sl + 1, MAX_PATH - (sl + 1 - path), L"lhpvr_hudshot");
            if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) {
                DeleteFileW(path);
                IDirect3DSurface9* sys = nullptr;
                if (SUCCEEDED(g_dev->CreateOffscreenPlainSurface(kW, kH, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &sys, nullptr)) &&
                    SUCCEEDED(g_dev->GetRenderTargetData(g_surf[g_share->published], sys))) {
                    D3DLOCKED_RECT r{};
                    if (SUCCEEDED(sys->LockRect(&r, nullptr, D3DLOCK_READONLY))) {
                        wcscpy_s(sl + 1, MAX_PATH - (sl + 1 - path), L"lhpvr_hud.bmp");
                        FILE* f = nullptr;
                        if (_wfopen_s(&f, path, L"wb") == 0 && f) {
                            BITMAPFILEHEADER fh{};
                            BITMAPINFOHEADER ih{};
                            ih.biSize = sizeof(ih), ih.biWidth = kW, ih.biHeight = -static_cast<LONG>(kH);
                            ih.biPlanes = 1, ih.biBitCount = 32, ih.biCompression = BI_RGB;
                            fh.bfType = 0x4D42, fh.bfOffBits = sizeof(fh) + sizeof(ih);
                            fh.bfSize = fh.bfOffBits + kW * kH * 4;
                            fwrite(&fh, sizeof(fh), 1, f), fwrite(&ih, sizeof(ih), 1, f);
                            for (UINT y = 0; y < kH; ++y) fwrite(static_cast<char*>(r.pBits) + y * r.Pitch, 4, kW, f);
                            fclose(f);
                            LOG_I("hud_panel: HUD picture saved to lhpvr_hud.bmp");
                        }
                        sys->UnlockRect();
                    }
                }
                if (sys) sys->Release();
            }
        }
    }
    // back buffer for the next frame
    IDirect3DSurface9* b = nullptr;
    if (SUCCEEDED(g_dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &b)) && b) {
        g_back = b;
        b->Release();  // the swap chain keeps it alive
    }
}

}  // namespace lhpvr::hud_panel
