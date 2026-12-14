// Stutter probe (diagnostics.hitch_probe): finds frames that take much longer
// than their neighbours and logs what happened inside them - shader compiles
// (D3DX, from source text), shader objects created on the device, textures
// created, and how long the mod's own per-frame work took. Answers "is the
// stutter shader compilation, texture streaming, or us?" from the log alone.
#include "diagnostics/hitch_probe.h"
#include "render/hud_panel.h"

#include <windows.h>
#include <d3d9.h>

#include <MinHook.h>

#include <cstdio>

#include "core/config.h"
#include "core/time_scale.h"
#include "diagnostics/log.h"

namespace lhpvr::hitch_probe {
namespace {

struct D3DXMACRO_ {  // d3dx9 D3DXMACRO
    const char* Name;
    const char* Definition;
};

constexpr int kCreateTexture = 23;
constexpr int kCreateVertexShader = 91;
constexpr int kCreatePixelShader = 106;

double g_ticksToMs = 0.0;
LONGLONG Now() { return time_scale::RealQpc(); }

// counters for the frame in progress (render thread; compiles may come from
// loader threads, so these are atomics-free but only read at Present - a
// rare torn count is harmless for a diagnostic)
struct Counts {
    unsigned compiles = 0, shaders = 0, textures = 0;
    double compileMs = 0, shaderMs = 0, textureMs = 0;
    char lastProfile[16] = "";
};
volatile LONG g_lock = 0;
Counts g_cur;
void Lock() { while (InterlockedExchange(&g_lock, 1)) YieldProcessor(); }
void Unlock() { InterlockedExchange(&g_lock, 0); }

template <typename F>
auto Timed(double Counts::*ms, unsigned Counts::*n, F&& f) {
    const LONGLONG t0 = Now();
    auto r = f();
    const double d = (Now() - t0) * g_ticksToMs;
    Lock();
    g_cur.*ms += d;
    ++(g_cur.*n);
    Unlock();
    return r;
}

// ---- device hooks
using CreateTex_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                                IDirect3DTexture9**, HANDLE*);
using CreateVS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**);
using CreatePS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const DWORD*, IDirect3DPixelShader9**);
CreateTex_t g_realTex = nullptr;
CreateVS_t g_realVS = nullptr;
CreatePS_t g_realPS = nullptr;

HRESULT STDMETHODCALLTYPE HookTex(IDirect3DDevice9* d, UINT w, UINT h, UINT lv, DWORD u, D3DFORMAT f, D3DPOOL p,
                                  IDirect3DTexture9** t, HANDLE* s) {
    return Timed(&Counts::textureMs, &Counts::textures, [&] { return g_realTex(d, w, h, lv, u, f, p, t, s); });
}
HRESULT STDMETHODCALLTYPE HookVS(IDirect3DDevice9* d, const DWORD* fn, IDirect3DVertexShader9** o) {
    const HRESULT hr = Timed(&Counts::shaderMs, &Counts::shaders, [&] { return g_realVS(d, fn, o); });
    if (SUCCEEDED(hr) && o) hud_panel::NoteVertexShader(fn, *o);  // hud.panel needs every new vertex shader too
    return hr;
}
HRESULT STDMETHODCALLTYPE HookPS(IDirect3DDevice9* d, const DWORD* fn, IDirect3DPixelShader9** o) {
    return Timed(&Counts::shaderMs, &Counts::shaders, [&] { return g_realPS(d, fn, o); });
}

// ---- d3dx9_41 compile entry points (stdcall; arguments passed through untouched)
using Assemble_t = HRESULT(WINAPI*)(const char*, UINT, const void*, void*, DWORD, void**, void**);
using Effect_t = HRESULT(WINAPI*)(void*, const void*, UINT, const void*, void*, DWORD, void*, void**, void**);
using EffectEx_t = HRESULT(WINAPI*)(void*, const void*, UINT, const void*, void*, const char*, DWORD, void*, void**,
                                    void**);
Assemble_t g_realAssemble = nullptr;
Effect_t g_realEffect = nullptr;
EffectEx_t g_realEffectEx = nullptr;

HRESULT WINAPI HookAssemble(const char* src, UINT len, const void* defs, void* inc, DWORD fl, void** sh, void** err) {
    return Timed(&Counts::compileMs, &Counts::compiles, [&] { return g_realAssemble(src, len, defs, inc, fl, sh, err); });
}
HRESULT WINAPI HookEffect(void* dev, const void* src, UINT len, const void* defs, void* inc, DWORD fl, void* pool,
                          void** fx, void** err) {
    return Timed(&Counts::compileMs, &Counts::compiles, [&] { return g_realEffect(dev, src, len, defs, inc, fl, pool, fx, err); });
}
HRESULT WINAPI HookEffectEx(void* dev, const void* src, UINT len, const void* defs, void* inc, const char* skip,
                            DWORD fl, void* pool, void** fx, void** err) {
    return Timed(&Counts::compileMs, &Counts::compiles,
                 [&] { return g_realEffectEx(dev, src, len, defs, inc, skip, fl, pool, fx, err); });
}

bool HookAt(void* target, void* detour, void** orig) {
    if (!target) return false;
    MH_STATUS s = MH_CreateHook(target, detour, orig);
    if (s == MH_OK) s = MH_EnableHook(target);
    return s == MH_OK;
}

// ---- per-frame bookkeeping (render thread)
bool g_on = false;
LONGLONG g_last = 0;
double g_avg = 0.0;  // smoothed frame interval, ms
unsigned g_frames = 0, g_hitches = 0, g_logged = 0, g_compilesTotal = 0, g_compilesInHitches = 0;
double g_compileStallMs = 0.0;
double g_worst = 0.0;
DWORD g_summaryTick = 0;

}  // namespace

void NoteCompile(double ms, const char* profile) {
    if (!g_on) return;
    Lock();
    g_cur.compileMs += ms;
    ++g_cur.compiles;
    if (profile) strncpy_s(g_cur.lastProfile, profile, _TRUNCATE);
    Unlock();
}

void DumpCompile(const char* src, unsigned len, const void* defs, const char* fn, const char* prof, unsigned long fl,
                 double ms, long hr) {
    static LONG n = 0;
    const LONG i = InterlockedIncrement(&n);
    if (i == 1) CreateDirectoryW(L"lhpvr-shaderdump", nullptr);
    wchar_t path[MAX_PATH];
    swprintf_s(path, L"lhpvr-shaderdump\\%05ld.txt", i);
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") != 0 || !f) return;
    fprintf(f, "// entry=%s profile=%s flags=0x%08lX ms=%.2f hr=0x%08lX\n", fn ? fn : "", prof ? prof : "", fl, ms,
            static_cast<unsigned long>(hr));
    for (auto* d = static_cast<const D3DXMACRO_*>(defs); d && d->Name; ++d)
        fprintf(f, "// define %s=%s\n", d->Name, d->Definition ? d->Definition : "");
    fwrite(src, 1, len, f);
    fclose(f);
}

void Install(IDirect3DDevice9* dev, bool reconHooksShaders) {
    if (!live_config::Get()->GetBool("diagnostics.hitch_probe")) return;
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    g_ticksToMs = 1000.0 / static_cast<double>(f.QuadPart);
    void** vt = *reinterpret_cast<void***>(dev);
    int n = 0;
    n += HookAt(vt[kCreateTexture], reinterpret_cast<void*>(&HookTex), reinterpret_cast<void**>(&g_realTex));
    if (!reconHooksShaders)
        n += HookAt(vt[kCreateVertexShader], reinterpret_cast<void*>(&HookVS), reinterpret_cast<void**>(&g_realVS));
    n += HookAt(vt[kCreatePixelShader], reinterpret_cast<void*>(&HookPS), reinterpret_cast<void**>(&g_realPS));
    int x = 0;
    if (HMODULE dx = GetModuleHandleW(L"d3dx9_41.dll")) {
        x += HookAt(reinterpret_cast<void*>(GetProcAddress(dx, "D3DXAssembleShader")),
                    reinterpret_cast<void*>(&HookAssemble), reinterpret_cast<void**>(&g_realAssemble));
        x += HookAt(reinterpret_cast<void*>(GetProcAddress(dx, "D3DXCreateEffect")), reinterpret_cast<void*>(&HookEffect),
                    reinterpret_cast<void**>(&g_realEffect));
        x += HookAt(reinterpret_cast<void*>(GetProcAddress(dx, "D3DXCreateEffectEx")),
                    reinterpret_cast<void*>(&HookEffectEx), reinterpret_cast<void**>(&g_realEffectEx));
    }
    g_on = true;
    g_summaryTick = GetTickCount();
    LOG_I("hitch_probe: on (%d device hooks, %d other d3dx9_41 compile hooks)", n, x);
}

double g_partMod = 0.0, g_partPresent = 0.0, g_partClock = 0.0;
void NoteModAfterBridge(double ms) { g_partMod = ms; }
void NotePresent(double presentMs, double clockMs) { g_partPresent = presentMs, g_partClock = clockMs; }
void LastParts(double& m, double& p, double& c) { m = g_partMod, p = g_partPresent, c = g_partClock; }

void OnPresent(double modMs) {
    if (!g_on) return;
    const LONGLONG now = Now();
    Lock();
    const Counts c = g_cur;
    g_cur = Counts{};
    Unlock();
    g_compilesTotal += c.compiles;
    g_compileStallMs += c.compileMs;
    ++g_frames;
    if (g_last) {
        const double dt = (now - g_last) * g_ticksToMs;
        const bool warm = g_frames > 120;
        if (warm && dt > g_avg * 3.0 && dt > g_avg + 8.0) {
            ++g_hitches;
            g_compilesInHitches += c.compiles;
            if (dt > g_worst) g_worst = dt;
            if (g_logged < 200) {
                ++g_logged;
                LOG_I("hitch: %.1f ms frame (usual %.1f) - d3dx compiles %u (%.1f ms%s%s), shaders created %u (%.1f ms), "
                      "textures created %u (%.1f ms), mod work %.2f ms",
                      dt, g_avg, c.compiles, c.compileMs, c.lastProfile[0] ? ", last " : "", c.lastProfile, c.shaders,
                      c.shaderMs, c.textures, c.textureMs, modMs);
            }
        } else {
            g_avg = g_avg <= 0.0 ? dt : g_avg + (dt - g_avg) * 0.05;  // hitches don't drag the baseline
        }
    }
    g_last = now;
    const DWORD t = GetTickCount();
    if (t - g_summaryTick >= 10000) {  // GetTickCount runs fast while cutscenes fast-forward
        LOG_I("hitch_probe: last 10 s %u frames, %u hitches (worst %.1f ms), d3dx compiles %u (%u inside hitches), game held up by compiling %.0f ms",
              g_frames, g_hitches, g_worst, g_compilesTotal, g_compilesInHitches, g_compileStallMs);
        g_summaryTick = t;
        g_frames = g_hitches = g_compilesTotal = g_compilesInHitches = 0;
        g_compileStallMs = 0.0;
        g_worst = 0.0;
    }
}

}  // namespace lhpvr::hitch_probe
