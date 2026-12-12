// dev.ex_survey (developer, default off): counts how the game creates and locks
// its textures and buffers, to size the D3D9Ex upgrade (BUG-001): an Ex device
// has no D3DPOOL_MANAGED, so every managed resource would need a stand-in.
// Read-only: every call is passed through unchanged.
#include "diagnostics/ex_survey.h"

#include <windows.h>
#include <d3d9.h>

#include <mutex>
#include <unordered_set>

#include "MinHook.h"
#include "core/config.h"
#include "diagnostics/log.h"

namespace lhpvr::ex_survey {
namespace {

struct Tally {
    long tex[4] = {}, cube[4] = {}, vol[4] = {}, vb[4] = {}, ib[4] = {};  // by pool: DEFAULT MANAGED SYSTEMMEM SCRATCH
    long texDynamic = 0, vbDynamic = 0, rt = 0, depth = 0;
    long lockManagedTex = 0, lockManagedVb = 0, lockManagedIb = 0, lockSurface = 0, lockOther = 0;
    long updateTexture = 0, reset = 0, getRtData = 0;
};
Tally g_t;
std::mutex g_m;
std::unordered_set<const void*> g_managed;

int PoolIx(D3DPOOL p) { return p >= 0 && p <= 3 ? static_cast<int>(p) : 3; }
void Note(long (&arr)[4], D3DPOOL p, const void* obj) {
    std::lock_guard<std::mutex> l(g_m);
    ++arr[PoolIx(p)];
    if (p == D3DPOOL_MANAGED && obj) g_managed.insert(obj);
}
bool IsManaged(const void* obj) {
    std::lock_guard<std::mutex> l(g_m);
    return g_managed.count(obj) != 0;
}

#define REAL(name, ret, ...)              \
    using name##_t = ret(STDMETHODCALLTYPE*)(__VA_ARGS__); \
    name##_t g_##name = nullptr;

REAL(CreateTexture, HRESULT, IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9**, HANDLE*)
REAL(CreateVolumeTexture, HRESULT, IDirect3DDevice9*, UINT, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
     IDirect3DVolumeTexture9**, HANDLE*)
REAL(CreateCubeTexture, HRESULT, IDirect3DDevice9*, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DCubeTexture9**, HANDLE*)
REAL(CreateVertexBuffer, HRESULT, IDirect3DDevice9*, UINT, DWORD, DWORD, D3DPOOL, IDirect3DVertexBuffer9**, HANDLE*)
REAL(CreateIndexBuffer, HRESULT, IDirect3DDevice9*, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DIndexBuffer9**, HANDLE*)
REAL(CreateRenderTarget, HRESULT, IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
     IDirect3DSurface9**, HANDLE*)
REAL(CreateDepthStencilSurface, HRESULT, IDirect3DDevice9*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
     IDirect3DSurface9**, HANDLE*)
REAL(UpdateTexture, HRESULT, IDirect3DDevice9*, IDirect3DBaseTexture9*, IDirect3DBaseTexture9*)
REAL(GetRenderTargetData, HRESULT, IDirect3DDevice9*, IDirect3DSurface9*, IDirect3DSurface9*)
REAL(TexLock, HRESULT, IDirect3DTexture9*, UINT, D3DLOCKED_RECT*, const RECT*, DWORD)
REAL(VbLock, HRESULT, IDirect3DVertexBuffer9*, UINT, UINT, void**, DWORD)
REAL(IbLock, HRESULT, IDirect3DIndexBuffer9*, UINT, UINT, void**, DWORD)
REAL(SurfLock, HRESULT, IDirect3DSurface9*, D3DLOCKED_RECT*, const RECT*, DWORD)

HRESULT STDMETHODCALLTYPE HCreateTexture(IDirect3DDevice9* d, UINT w, UINT h, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                                         IDirect3DTexture9** t, HANDLE* s) {
    const HRESULT r = g_CreateTexture(d, w, h, lv, u, f, p, t, s);
    if (SUCCEEDED(r)) {
        Note(g_t.tex, p, *t);
        if (u & D3DUSAGE_DYNAMIC) InterlockedIncrement(&g_t.texDynamic);
        if (u & D3DUSAGE_RENDERTARGET) InterlockedIncrement(&g_t.rt);
        if (u & D3DUSAGE_DEPTHSTENCIL) InterlockedIncrement(&g_t.depth);
    }
    return r;
}
HRESULT STDMETHODCALLTYPE HCreateVolumeTexture(IDirect3DDevice9* d, UINT w, UINT h, UINT dp, UINT lv, DWORD u,
                                               D3DFORMAT f, D3DPOOL p, IDirect3DVolumeTexture9** t, HANDLE* s) {
    const HRESULT r = g_CreateVolumeTexture(d, w, h, dp, lv, u, f, p, t, s);
    if (SUCCEEDED(r)) Note(g_t.vol, p, *t);
    return r;
}
HRESULT STDMETHODCALLTYPE HCreateCubeTexture(IDirect3DDevice9* d, UINT e, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                                             IDirect3DCubeTexture9** t, HANDLE* s) {
    const HRESULT r = g_CreateCubeTexture(d, e, lv, u, f, p, t, s);
    if (SUCCEEDED(r)) Note(g_t.cube, p, *t);
    return r;
}
HRESULT STDMETHODCALLTYPE HCreateVertexBuffer(IDirect3DDevice9* d, UINT len, DWORD u, DWORD fvf, D3DPOOL p,
                                              IDirect3DVertexBuffer9** b, HANDLE* s) {
    const HRESULT r = g_CreateVertexBuffer(d, len, u, fvf, p, b, s);
    if (SUCCEEDED(r)) {
        Note(g_t.vb, p, *b);
        if (u & D3DUSAGE_DYNAMIC) InterlockedIncrement(&g_t.vbDynamic);
    }
    return r;
}
HRESULT STDMETHODCALLTYPE HCreateIndexBuffer(IDirect3DDevice9* d, UINT len, DWORD u, D3DFORMAT f, D3DPOOL p,
                                             IDirect3DIndexBuffer9** b, HANDLE* s) {
    const HRESULT r = g_CreateIndexBuffer(d, len, u, f, p, b, s);
    if (SUCCEEDED(r)) Note(g_t.ib, p, *b);
    return r;
}
HRESULT STDMETHODCALLTYPE HCreateRenderTarget(IDirect3DDevice9* d, UINT w, UINT h, D3DFORMAT f, D3DMULTISAMPLE_TYPE m,
                                              DWORD q, BOOL l, IDirect3DSurface9** o, HANDLE* s) {
    InterlockedIncrement(&g_t.rt);
    return g_CreateRenderTarget(d, w, h, f, m, q, l, o, s);
}
HRESULT STDMETHODCALLTYPE HCreateDepthStencilSurface(IDirect3DDevice9* d, UINT w, UINT h, D3DFORMAT f,
                                                     D3DMULTISAMPLE_TYPE m, DWORD q, BOOL dc, IDirect3DSurface9** o,
                                                     HANDLE* s) {
    InterlockedIncrement(&g_t.depth);
    return g_CreateDepthStencilSurface(d, w, h, f, m, q, dc, o, s);
}
HRESULT STDMETHODCALLTYPE HUpdateTexture(IDirect3DDevice9* d, IDirect3DBaseTexture9* a, IDirect3DBaseTexture9* b) {
    InterlockedIncrement(&g_t.updateTexture);
    return g_UpdateTexture(d, a, b);
}
HRESULT STDMETHODCALLTYPE HGetRenderTargetData(IDirect3DDevice9* d, IDirect3DSurface9* a, IDirect3DSurface9* b) {
    InterlockedIncrement(&g_t.getRtData);
    return g_GetRenderTargetData(d, a, b);
}
HRESULT STDMETHODCALLTYPE HTexLock(IDirect3DTexture9* t, UINT lv, D3DLOCKED_RECT* r, const RECT* rc, DWORD fl) {
    InterlockedIncrement(IsManaged(t) ? &g_t.lockManagedTex : &g_t.lockOther);
    return g_TexLock(t, lv, r, rc, fl);
}
HRESULT STDMETHODCALLTYPE HVbLock(IDirect3DVertexBuffer9* b, UINT o, UINT n, void** p, DWORD fl) {
    InterlockedIncrement(IsManaged(b) ? &g_t.lockManagedVb : &g_t.lockOther);
    return g_VbLock(b, o, n, p, fl);
}
HRESULT STDMETHODCALLTYPE HIbLock(IDirect3DIndexBuffer9* b, UINT o, UINT n, void** p, DWORD fl) {
    InterlockedIncrement(IsManaged(b) ? &g_t.lockManagedIb : &g_t.lockOther);
    return g_IbLock(b, o, n, p, fl);
}
HRESULT STDMETHODCALLTYPE HSurfLock(IDirect3DSurface9* s, D3DLOCKED_RECT* r, const RECT* rc, DWORD fl) {
    InterlockedIncrement(&g_t.lockSurface);
    return g_SurfLock(s, r, rc, fl);
}

int Hook(void* target, void* detour, void** orig) {
    if (!target) return 0;
    MH_STATUS s = MH_CreateHook(target, detour, orig);
    if (s == MH_OK) s = MH_EnableHook(target);
    return s == MH_OK ? 1 : 0;
}
void* Vt(void* obj, int i) { return (*reinterpret_cast<void***>(obj))[i]; }

bool g_on = false;
DWORD g_tick = 0;

}  // namespace

void Install(IDirect3DDevice9* dev) {
    if (!live_config::Get()->GetBool("dev.ex_survey") || g_on) return;
    int n = 0;
    n += Hook(Vt(dev, 23), (void*)&HCreateTexture, (void**)&g_CreateTexture);
    n += Hook(Vt(dev, 24), (void*)&HCreateVolumeTexture, (void**)&g_CreateVolumeTexture);
    n += Hook(Vt(dev, 25), (void*)&HCreateCubeTexture, (void**)&g_CreateCubeTexture);
    n += Hook(Vt(dev, 26), (void*)&HCreateVertexBuffer, (void**)&g_CreateVertexBuffer);
    n += Hook(Vt(dev, 27), (void*)&HCreateIndexBuffer, (void**)&g_CreateIndexBuffer);
    n += Hook(Vt(dev, 28), (void*)&HCreateRenderTarget, (void**)&g_CreateRenderTarget);
    n += Hook(Vt(dev, 29), (void*)&HCreateDepthStencilSurface, (void**)&g_CreateDepthStencilSurface);
    n += Hook(Vt(dev, 31), (void*)&HUpdateTexture, (void**)&g_UpdateTexture);
    n += Hook(Vt(dev, 32), (void*)&HGetRenderTargetData, (void**)&g_GetRenderTargetData);
    // resource vtables: from throwaway objects (shared by every object of that type)
    IDirect3DTexture9* t = nullptr;
    IDirect3DVertexBuffer9* vb = nullptr;
    IDirect3DIndexBuffer9* ib = nullptr;
    IDirect3DSurface9* s = nullptr;
    if (SUCCEEDED(dev->CreateTexture(4, 4, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &t, nullptr))) {
        n += Hook(Vt(t, 19), (void*)&HTexLock, (void**)&g_TexLock);
        if (SUCCEEDED(t->GetSurfaceLevel(0, &s))) n += Hook(Vt(s, 13), (void*)&HSurfLock, (void**)&g_SurfLock), s->Release();
        t->Release();
    }
    if (SUCCEEDED(dev->CreateVertexBuffer(64, 0, 0, D3DPOOL_MANAGED, &vb, nullptr)))
        n += Hook(Vt(vb, 11), (void*)&HVbLock, (void**)&g_VbLock), vb->Release();
    if (SUCCEEDED(dev->CreateIndexBuffer(64, 0, D3DFMT_INDEX16, D3DPOOL_MANAGED, &ib, nullptr)))
        n += Hook(Vt(ib, 11), (void*)&HIbLock, (void**)&g_IbLock), ib->Release();
    g_on = true;
    g_tick = GetTickCount();
    LOG_I("ex_survey: on (%d hooks)", n);
}

void OnPresent() {
    if (!g_on || GetTickCount() - g_tick < 10000) return;
    g_tick = GetTickCount();
    const Tally& t = g_t;
    LOG_I("ex_survey: created (pools default/managed/sysmem/scratch) tex %ld/%ld/%ld/%ld cube %ld/%ld/%ld vol %ld/%ld/%ld "
          "vb %ld/%ld/%ld ib %ld/%ld/%ld; dynamic tex %ld vb %ld; rt %ld depth %ld",
          t.tex[0], t.tex[1], t.tex[2], t.tex[3], t.cube[0], t.cube[1], t.cube[2], t.vol[0], t.vol[1], t.vol[2], t.vb[0],
          t.vb[1], t.vb[2], t.ib[0], t.ib[1], t.ib[2], t.texDynamic, t.vbDynamic, t.rt, t.depth);
    LOG_I("ex_survey: locks on managed tex %ld vb %ld ib %ld; surface locks %ld; other locks %ld; UpdateTexture %ld; "
          "GetRenderTargetData %ld",
          t.lockManagedTex, t.lockManagedVb, t.lockManagedIb, t.lockSurface, t.lockOther, t.updateTexture, t.getRtData);
}

}  // namespace lhpvr::ex_survey
