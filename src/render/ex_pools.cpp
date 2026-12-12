// vr.d3d9ex: the game's device is created as D3D9Ex so eye pictures can be
// shared with the headset host on the GPU (BUG-001). D3D9Ex has no
// D3DPOOL_MANAGED; this game creates ~2,500 managed textures and ~1,800
// managed vertex/index buffers (dev.ex_survey, 2026-12-12) and locks them only
// while loading. Stand-ins, chosen so the game's own calls keep working:
//   - textures (2D, cube, volume): D3DPOOL_DEFAULT + D3DUSAGE_DYNAMIC, which an
//     Ex device lets the CPU lock like a managed one
//   - vertex/index buffers: D3DPOOL_DEFAULT (lockable as they are)
// An Ex device never loses DEFAULT-pool resources, so nothing needs restoring.
// If a stand-in can't be created the call is retried without DYNAMIC, and the
// failure is logged (never silent).
#include "render/ex_pools.h"

#include <windows.h>
#include <d3d9.h>

#include "MinHook.h"
#include "diagnostics/log.h"

namespace lhpvr::ex_pools {
namespace {

using CreateTex_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                                IDirect3DTexture9**, HANDLE*);
using CreateVol_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                                IDirect3DVolumeTexture9**, HANDLE*);
using CreateCube_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                                 IDirect3DCubeTexture9**, HANDLE*);
using CreateVb_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**,
                                               HANDLE*);
using CreateIb_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                               IDirect3DIndexBuffer9**, HANDLE*);
CreateTex_t g_tex = nullptr;
CreateVol_t g_vol = nullptr;
CreateCube_t g_cube = nullptr;
CreateVb_t g_vb = nullptr;
CreateIb_t g_ib = nullptr;
volatile LONG g_converted = 0, g_failed = 0;
bool g_on = false;

// Dynamic textures can't also generate their own mipmaps.
DWORD TexUsage(DWORD u) { return (u & D3DUSAGE_AUTOGENMIPMAP) ? u : (u | D3DUSAGE_DYNAMIC); }

void Failed(const char* what, HRESULT hr, UINT a, UINT b, D3DFORMAT f) {
    if (InterlockedIncrement(&g_failed) <= 20)
        LOG_W("ex_pools: managed %s %ux%u fmt=%d could not be created on the Ex device (0x%08lX)", what, a, b, f, hr);
}

HRESULT STDMETHODCALLTYPE HTex(IDirect3DDevice9* d, UINT w, UINT h, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                               IDirect3DTexture9** t, HANDLE* s) {
    if (p != D3DPOOL_MANAGED) return g_tex(d, w, h, lv, u, f, p, t, s);
    InterlockedIncrement(&g_converted);
    HRESULT hr = g_tex(d, w, h, lv, TexUsage(u), f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) hr = g_tex(d, w, h, lv, u, f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) Failed("texture", hr, w, h, f);
    return hr;
}
HRESULT STDMETHODCALLTYPE HVol(IDirect3DDevice9* d, UINT w, UINT h, UINT dp, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                               IDirect3DVolumeTexture9** t, HANDLE* s) {
    if (p != D3DPOOL_MANAGED) return g_vol(d, w, h, dp, lv, u, f, p, t, s);
    InterlockedIncrement(&g_converted);
    HRESULT hr = g_vol(d, w, h, dp, lv, TexUsage(u), f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) hr = g_vol(d, w, h, dp, lv, u, f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) Failed("volume texture", hr, w, h, f);
    return hr;
}
HRESULT STDMETHODCALLTYPE HCube(IDirect3DDevice9* d, UINT e, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                                IDirect3DCubeTexture9** t, HANDLE* s) {
    if (p != D3DPOOL_MANAGED) return g_cube(d, e, lv, u, f, p, t, s);
    InterlockedIncrement(&g_converted);
    HRESULT hr = g_cube(d, e, lv, TexUsage(u), f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) hr = g_cube(d, e, lv, u, f, D3DPOOL_DEFAULT, t, s);
    if (FAILED(hr)) Failed("cube texture", hr, e, e, f);
    return hr;
}
HRESULT STDMETHODCALLTYPE HVb(IDirect3DDevice9* d, UINT len, DWORD u, DWORD fvf, D3DPOOL p, IDirect3DVertexBuffer9** b,
                              HANDLE* s) {
    if (p != D3DPOOL_MANAGED) return g_vb(d, len, u, fvf, p, b, s);
    InterlockedIncrement(&g_converted);
    const HRESULT hr = g_vb(d, len, u, fvf, D3DPOOL_DEFAULT, b, s);
    if (FAILED(hr)) Failed("vertex buffer", hr, len, 1, D3DFMT_UNKNOWN);
    return hr;
}
HRESULT STDMETHODCALLTYPE HIb(IDirect3DDevice9* d, UINT len, DWORD u, D3DFORMAT f, D3DPOOL p, IDirect3DIndexBuffer9** b,
                              HANDLE* s) {
    if (p != D3DPOOL_MANAGED) return g_ib(d, len, u, f, p, b, s);
    InterlockedIncrement(&g_converted);
    const HRESULT hr = g_ib(d, len, u, f, D3DPOOL_DEFAULT, b, s);
    if (FAILED(hr)) Failed("index buffer", hr, len, 1, f);
    return hr;
}

int Hook(void* target, void* detour, void** orig) {
    MH_STATUS s = MH_CreateHook(target, detour, orig);
    if (s == MH_OK) s = MH_EnableHook(target);
    return s == MH_OK ? 1 : 0;
}

}  // namespace

bool Install(IDirect3DDevice9* dev) {
    void** vt = *reinterpret_cast<void***>(dev);
    int n = 0;
    n += Hook(vt[23], reinterpret_cast<void*>(&HTex), reinterpret_cast<void**>(&g_tex));
    n += Hook(vt[24], reinterpret_cast<void*>(&HVol), reinterpret_cast<void**>(&g_vol));
    n += Hook(vt[25], reinterpret_cast<void*>(&HCube), reinterpret_cast<void**>(&g_cube));
    n += Hook(vt[26], reinterpret_cast<void*>(&HVb), reinterpret_cast<void**>(&g_vb));
    n += Hook(vt[27], reinterpret_cast<void*>(&HIb), reinterpret_cast<void**>(&g_ib));
    g_on = n == 5;
    if (g_on)
        LOG_I("ex_pools: on - managed textures/buffers get Ex-device stand-ins");
    else
        LOG_E("ex_pools: only %d of 5 hooks installed - managed resources will fail on the Ex device", n);
    return g_on;
}

void LogStats() {
    if (g_on) LOG_I("ex_pools: %ld managed resources given stand-ins, %ld failed", g_converted, g_failed);
}

}  // namespace lhpvr::ex_pools
