#include "render/recon.h"

#include <windows.h>
#include <psapi.h>

#include <MinHook.h>

#include <share.h>

#include <cmath>
#include <cstdio>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "core/entry.h"
#include "core/config.h"
#include "diagnostics/log.h"
#include "diagnostics/watch.h"
#include "render/ctab.h"
#include "render/motion_blur.h"
#include "render/target_ring.h"

namespace lhpvr::recon {
namespace {

// IDirect3DDevice9 vtable slots (d3d9.h declaration order)
constexpr int kDrawPrimitive = 81;
constexpr int kDrawIndexedPrimitive = 82;
constexpr int kCreateVertexShader = 91;
constexpr int kSetVertexShader = 92;

using DrawPrimitive_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using DrawIndexedPrimitive_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT,
                                                           UINT, UINT);
using CreateVertexShader_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**);
using SetVertexShader_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DVertexShader9*);

DrawPrimitive_t g_realDraw = nullptr;
DrawIndexedPrimitive_t g_realDrawIndexed = nullptr;
CreateVertexShader_t g_realCreateVS = nullptr;
SetVertexShader_t g_realSetVS = nullptr;

struct ShaderInfo {
    int id = 0;
    std::vector<ShaderConstant> constants;
    std::vector<uint32_t> code;  // bytecode, written out for shaders used in a dump
};

// Camera-related uniform names (from the game's VertexShaderSemantics table).
const char* const kCameraNames[] = {"vs_view", "projection", "viewProj", "worldViewProj", "worldView",
                                    "world", "prevView", "vs_projection_params", "vs_frustum_params",
                                    "vs_screenSize", "vs_viewportScaleBias", "vs_inverse_projection_xy"};

std::mutex g_mutex;  // guards g_shaders/g_latest (shader creation may be on a loader thread)
std::map<IDirect3DVertexShader9*, ShaderInfo> g_shaders;
std::map<std::string, std::vector<float>> g_latest;  // name -> last uploaded value
int g_nextShaderId = 1;

// Render-thread state
IDirect3DVertexShader9* g_currentVS = nullptr;
float g_shadow[256][4] = {};
bool g_dumping = false;
FILE* g_dump = nullptr;
int g_dumpIndex = 0;
uint32_t g_frame = 0, g_drawsThisFrame = 0;
std::map<std::string, std::vector<float>> g_printed;  // per-dump: last printed value per name
std::set<int> g_shadersUsedInDump;

bool IsCameraName(const std::string& n) {
    for (const char* c : kCameraNames)
        if (n == c) return true;
    return false;
}

void Hook(IDirect3DDevice9* dev, int slot, void* detour, void** orig, const char* name) {
    void* target = (*reinterpret_cast<void***>(dev))[slot];
    MH_STATUS s = MH_CreateHook(target, detour, orig);
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s == MH_OK) LOG_I("recon: hook %s installed", name);
    else LOG_E("recon: hook %s failed: %s", name, MH_StatusToString(s));
}

void WriteMatrix(FILE* f, const float* v, int floats) {
    for (int r = 0; r < floats / 4; ++r)
        fprintf(f, "      [% .6f % .6f % .6f % .6f]\n", v[r * 4 + 0], v[r * 4 + 1], v[r * 4 + 2], v[r * 4 + 3]);
}

// Called for every draw: record camera constants of the bound shader.
void OnDraw(const char* kind, UINT count) {
    ++g_drawsThisFrame;
    if (!g_currentVS) return;
    ShaderInfo info;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_shaders.find(g_currentVS);
        if (it == g_shaders.end()) return;
        info = it->second;
        for (const auto& c : info.constants) {
            if (!IsCameraName(c.name) || c.registerIndex + c.registerCount > 256) continue;
            const int n = std::min<int>(c.registerCount, 4) * 4;
            g_latest[c.name].assign(&g_shadow[c.registerIndex][0], &g_shadow[c.registerIndex][0] + n);
        }
    }
    if (!g_dumping || !g_dump) return;
    g_shadersUsedInDump.insert(info.id);
    fprintf(g_dump, "draw %u: %s count=%u shader=%d\n", g_drawsThisFrame, kind, count, info.id);
    for (const auto& c : info.constants) {
        if (!IsCameraName(c.name) || c.registerIndex + c.registerCount > 256) continue;
        const int n = std::min<int>(c.registerCount, 4) * 4;
        std::vector<float> v(&g_shadow[c.registerIndex][0], &g_shadow[c.registerIndex][0] + n);
        auto& last = g_printed[c.name];
        if (last == v) continue;
        last = v;
        fprintf(g_dump, "    %s (c%u x%u) changed:\n", c.name.c_str(), c.registerIndex, c.registerCount);
        WriteMatrix(g_dump, v.data(), n);
    }
}

int CurrentShaderId() {
    if (!g_currentVS) return -1;
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_shaders.find(g_currentVS);
    return it != g_shaders.end() ? it->second.id : -1;
}

// BUG-018 test: dev.skip_draw_from..dev.skip_draw_to hides that range of draws (by number within the frame).
bool SkipThisDraw() {
    const int from = live_config::Get()->GetInt("dev.skip_draw_from");
    const int to = live_config::Get()->GetInt("dev.skip_draw_to");
    if (from <= 0 || to < from) return false;
    if (g_dumping && g_dump && static_cast<int>(g_drawsThisFrame) >= from && static_cast<int>(g_drawsThisFrame) <= to)
        fprintf(g_dump, "    (skipped by dev.skip_draw)\n");
    return static_cast<int>(g_drawsThisFrame) >= from && static_cast<int>(g_drawsThisFrame) <= to;
}

// BUG-018: for draws whose vertices are already in world space (shaders with
// viewProj but no world matrix), write the first vertex positions (read-only).
void DumpWorldVerts(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT start, UINT count) {
    IDirect3DVertexBuffer9* vb = nullptr;
    UINT off = 0, stride = 0;
    if (FAILED(d->GetStreamSource(0, &vb, &off, &stride)) || !vb) return;
    const UINT verts = t == D3DPT_TRIANGLELIST ? count * 3 : t == D3DPT_TRIANGLESTRIP ? count + 2 : count + 1;
    const UINT n = verts < 600 ? verts : 600;
    void* p = nullptr;
    if (stride >= 12 && SUCCEEDED(vb->Lock(off + start * stride, n * stride, &p, D3DLOCK_READONLY)) && p) {
        fprintf(g_dump, "    verts (type %d, stride %u, %u total):", static_cast<int>(t), stride, verts);
        for (UINT i = 0; i < n; ++i) {
            const float* v = reinterpret_cast<const float*>(static_cast<const char*>(p) + i * stride);
            fprintf(g_dump, " (%.3f %.3f %.3f)", v[0], v[1], v[2]);
        }
        fprintf(g_dump, "\n");
        vb->Unlock();
    } else {
        fprintf(g_dump, "    verts: could not read (stride %u)\n", stride);
    }
    vb->Release();
}

HRESULT STDMETHODCALLTYPE HookDraw(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT start, UINT count) {
    OnDraw("DP", count);
    int id = -1;
    if (g_currentVS) {
        std::lock_guard<std::mutex> lock(g_mutex);
        auto it = g_shaders.find(g_currentVS);
        if (it != g_shaders.end()) id = it->second.id;
    }
    if (SkipThisDraw()) return S_OK;
    const bool fx = id == 2 || id == 3 || id == 12;
    if (fx && g_dumping && g_dump) DumpWorldVerts(d, t, start, count);
    // BUG-018 test: dev.skip_fx = N skips world-space effect draws with N triangles (-1 = all)
    if (fx) {
        const int skip = live_config::Get()->GetInt("dev.skip_fx");
        if (skip == -1 || (skip > 0 && static_cast<UINT>(skip) == count)) return S_OK;
    }
    return g_realDraw(d, t, start, count);
}

HRESULT STDMETHODCALLTYPE HookDrawIndexed(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT base, UINT minIdx, UINT nv,
                                          UINT start, UINT count) {
    OnDraw("DIP", count);
    if (SkipThisDraw()) return S_OK;
    const int id = CurrentShaderId();
    const int skipShader = live_config::Get()->GetInt("dev.skip_shader");
    if (skipShader > 0 && id == skipShader) return S_OK;
    if (g_dumping && g_dump && (id == 115 || id == 83 || id == 351)) {
        // BUG-018: model-space points of the target-ring candidates (vertex buffer, read-only).
        IDirect3DVertexBuffer9* vb = nullptr;
        UINT off = 0, stride = 0;
        if (SUCCEEDED(d->GetStreamSource(0, &vb, &off, &stride)) && vb) {
            const UINT n = nv < 64 ? nv : 64;
            void* p = nullptr;
            if (stride >= 12 && SUCCEEDED(vb->Lock(off + (base + minIdx) * stride, n * stride, &p, D3DLOCK_READONLY)) && p) {
                fprintf(g_dump, "    model verts (stride %u, %u used):", stride, nv);
                for (UINT i = 0; i < n; ++i) {
                    const float* v = reinterpret_cast<const float*>(static_cast<const char*>(p) + i * stride);
                    fprintf(g_dump, " (%.3f %.3f %.3f)", v[0], v[1], v[2]);
                }
                fprintf(g_dump, "\n");
                vb->Unlock();
            }
            vb->Release();
        }
        IDirect3DVertexDeclaration9* decl = nullptr;
        if (SUCCEEDED(d->GetVertexDeclaration(&decl)) && decl) {
            D3DVERTEXELEMENT9 el[MAXD3DDECLLENGTH + 1];
            UINT ne = 0;
            if (SUCCEEDED(decl->GetDeclaration(el, &ne))) {
                fprintf(g_dump, "    decl:");
                for (UINT i = 0; i < ne && el[i].Stream != 0xFF; ++i)
                    fprintf(g_dump, " [s%u off%u type%u usage%u/%u]", el[i].Stream, el[i].Offset, el[i].Type,
                            el[i].Usage, el[i].UsageIndex);
                fprintf(g_dump, "\n");
            }
            decl->Release();
        }
    }
    target_ring::BeforeIndexedDraw(d, count);
    const HRESULT hr = g_realDrawIndexed(d, t, base, minIdx, nv, start, count);
    target_ring::AfterIndexedDraw(d);
    return hr;
}

// Render state the portal/stencil questions need (BUG-015): logged only
// while a frame dump is being written.
constexpr int kSetRenderTarget = 37, kSetDepthStencilSurface = 39, kClear = 43, kSetRenderState = 57;
using SetRT_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DSurface9*);
using SetDS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DSurface9*);
using Clear_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
using SetRS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DRENDERSTATETYPE, DWORD);
SetRT_t g_realSetRT = nullptr;
SetDS_t g_realSetDS = nullptr;
Clear_t g_realClear = nullptr;
SetRS_t g_realSetRS = nullptr;

const char* StateName(D3DRENDERSTATETYPE s) {
    switch (s) {
        case D3DRS_ZENABLE: return "ZENABLE";
        case D3DRS_ZWRITEENABLE: return "ZWRITE";
        case D3DRS_ZFUNC: return "ZFUNC";
        case D3DRS_STENCILENABLE: return "STENCIL";
        case D3DRS_STENCILFAIL: return "ST_FAIL";
        case D3DRS_STENCILZFAIL: return "ST_ZFAIL";
        case D3DRS_STENCILPASS: return "ST_PASS";
        case D3DRS_STENCILFUNC: return "ST_FUNC";
        case D3DRS_STENCILREF: return "ST_REF";
        case D3DRS_STENCILMASK: return "ST_MASK";
        case D3DRS_STENCILWRITEMASK: return "ST_WMASK";
        case D3DRS_COLORWRITEENABLE: return "COLORWRITE";
        case D3DRS_TWOSIDEDSTENCILMODE: return "ST_TWOSIDED";
        case D3DRS_SCISSORTESTENABLE: return "SCISSOR";
        case D3DRS_CLIPPLANEENABLE: return "CLIPPLANES";
        default: return nullptr;
    }
}

HRESULT STDMETHODCALLTYPE HookSetRS(IDirect3DDevice9* d, D3DRENDERSTATETYPE s, DWORD v) {
    if (g_dumping && g_dump)
        if (const char* n = StateName(s)) fprintf(g_dump, "  rs %s = %lu\n", n, v);
    return g_realSetRS(d, s, v);
}
IDirect3DSurface9* g_wiped[8] = {};
int g_wipedCount = 0;
HRESULT STDMETHODCALLTYPE HookSetRT(IDirect3DDevice9* d, DWORD i, IDirect3DSurface9* rt) {
    if (g_dumping && g_dump) {
        D3DSURFACE_DESC desc{};
        if (rt) rt->GetDesc(&desc);
        fprintf(g_dump, "  RT%lu = %p (%ux%u fmt %d)\n", i, static_cast<void*>(rt), desc.Width, desc.Height, desc.Format);
    }
    const HRESULT hr = g_realSetRT(d, i, rt);
    // BUG-018 test: while draws are being hidden, wipe each large picture to pink the
    // first time it is used in a frame, so hidden draws don't leave last frame's image.
    if (i == 0 && rt && SUCCEEDED(hr) && live_config::Get()->GetInt("dev.skip_draw_from") > 0) {
        D3DSURFACE_DESC desc{};
        rt->GetDesc(&desc);
        if (desc.Width >= 1024 && desc.Height < 4096) {
            bool seen = false;
            for (int k = 0; k < g_wipedCount; ++k) seen = seen || g_wiped[k] == rt;
            if (!seen && g_wipedCount < 8) {
                g_wiped[g_wipedCount++] = rt;
                g_realClear(d, 0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(255, 0, 255), 1.0f, 0);
            }
        }
    }
    return hr;
}
HRESULT STDMETHODCALLTYPE HookSetDS(IDirect3DDevice9* d, IDirect3DSurface9* ds) {
    if (g_dumping && g_dump) fprintf(g_dump, "  DS = %p\n", static_cast<void*>(ds));
    return g_realSetDS(d, ds);
}
HRESULT STDMETHODCALLTYPE HookClear(IDirect3DDevice9* d, DWORD n, const D3DRECT* r, DWORD flags, D3DCOLOR c, float z, DWORD st) {
    target_ring::NoteClear(d, n, flags);
    if (g_dumping && g_dump) fprintf(g_dump, "  CLEAR flags %lu rects %lu color %08lX z %.2f stencil %lu\n", flags, n, c, z, st);
    return g_realClear(d, n, r, flags, c, z, st);
}

// Textures and copies (BUG-015: which picture the portrait canvas reads).
constexpr int kSetTexture = 65, kSetPixelShader = 107;
using SetTexture_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, IDirect3DBaseTexture9*);
using SetPS_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DPixelShader9*);
SetTexture_t g_realSetTexture = nullptr;
SetPS_t g_realSetPS = nullptr;

}  // namespace

void NoteStretch(IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst, const RECT* dr, int f) {
    if (g_dumping && g_dump) {
        fprintf(g_dump, "  STRETCH %p -> %p", static_cast<void*>(src), static_cast<void*>(dst));
        if (sr) fprintf(g_dump, " src (%ld %ld %ld %ld)", sr->left, sr->top, sr->right, sr->bottom);
        if (dr) fprintf(g_dump, " dst (%ld %ld %ld %ld)", dr->left, dr->top, dr->right, dr->bottom);
        fprintf(g_dump, " filter %d\n", f);
    }
}

namespace {

HRESULT STDMETHODCALLTYPE HookSetTexture(IDirect3DDevice9* d, DWORD stage, IDirect3DBaseTexture9* t) {
    if (g_dumping && g_dump && t && t->GetType() == D3DRTYPE_TEXTURE) {
        IDirect3DSurface9* surf = nullptr;
        D3DSURFACE_DESC desc{};
        if (SUCCEEDED(static_cast<IDirect3DTexture9*>(t)->GetSurfaceLevel(0, &surf)) && surf) {
            surf->GetDesc(&desc);
            if (desc.Usage & D3DUSAGE_RENDERTARGET)
                fprintf(g_dump, "  tex s%lu = %p (surface %p %ux%u)\n", stage, static_cast<void*>(t), static_cast<void*>(surf),
                        desc.Width, desc.Height);
            surf->Release();
        }
    }
    return g_realSetTexture(d, stage, t);
}
HRESULT STDMETHODCALLTYPE HookSetPS(IDirect3DDevice9* d, IDirect3DPixelShader9* ps) {
    if (g_dumping && g_dump) fprintf(g_dump, "  PS = %p\n", static_cast<void*>(ps));
    return g_realSetPS(d, ps);
}

HRESULT STDMETHODCALLTYPE HookCreateVS(IDirect3DDevice9* d, const DWORD* code, IDirect3DVertexShader9** out) {
    const HRESULT hr = g_realCreateVS(d, code, out);
    if (SUCCEEDED(hr) && out && *out && code) {
        const size_t size = ShaderBytecodeSize(reinterpret_cast<const uint32_t*>(code), 1 << 20);
        ShaderInfo info;
        info.constants = ParseShaderConstantTable(reinterpret_cast<const uint32_t*>(code), size);
        info.code.assign(reinterpret_cast<const uint32_t*>(code), reinterpret_cast<const uint32_t*>(code) + size / 4);
        std::string cams;
        for (const auto& c : info.constants)
            if (IsCameraName(c.name)) cams += c.name + "=c" + std::to_string(c.registerIndex) + " ";
        std::lock_guard<std::mutex> lock(g_mutex);
        info.id = g_nextShaderId++;
        LOG_D("recon: VS %d created (%zu bytes, %zu constants) %s", info.id, size, info.constants.size(),
              cams.c_str());
        if (info.constants.empty() && info.id <= 5) LOG_W("recon: VS %d has no constant table", info.id);
        g_shaders[*out] = std::move(info);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE HookSetVS(IDirect3DDevice9* d, IDirect3DVertexShader9* vs) {
    g_currentVS = vs;
    return g_realSetVS(d, vs);
}

// Constant uploads come through motion_blur's hook (it owns SetVertexShaderConstantF).
void TapVSConstF(UINT start, const float* data, UINT count) {
    if (data && start < 256) {
        const UINT n = std::min<UINT>(count, 256 - start);
        memcpy(&g_shadow[start][0], data, n * 16);
    }
}

std::wstring ModFile(const wchar_t* name) { return entry::ModDir() + L"\\" + name; }

std::string ModuleOf(const void* addr) {
    HMODULE m = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            static_cast<LPCWSTR>(addr), &m))
        return "heap";
    char path[MAX_PATH];
    GetModuleFileNameA(m, path, MAX_PATH);
    const char* base = strrchr(path, '\\');
    char buf[MAX_PATH + 32];
    snprintf(buf, sizeof(buf), "%s+0x%X", base ? base + 1 : path,
             static_cast<unsigned>(reinterpret_cast<uintptr_t>(addr) - reinterpret_cast<uintptr_t>(m)));
    return buf;
}

bool Near(float a, float b) { return std::fabs(a - b) <= 1e-4f + 1e-4f * std::fabs(b); }

// Search all writable committed memory for a 4x4 matrix (as uploaded, and
// transposed). Skips our own shadow/latest copies.
void ScanFor(const char* name, const std::vector<float>& m) {
    if (m.size() < 16) {
        fprintf(g_dump, "\nSCAN %s: not seen this session\n", name);
        return;
    }
    float pat[2][16];
    for (int i = 0; i < 16; ++i) {
        pat[0][i] = m[i];
        pat[1][i] = m[(i % 4) * 4 + i / 4];
    }
    // A pattern needs some non-trivial values to be meaningful.
    fprintf(g_dump, "\nSCAN %s (as uploaded = 'regs', transposed = 'T'):\n", name);
    WriteMatrix(g_dump, m.data(), 16);
    int hits = 0;
    MEMORY_BASIC_INFORMATION mbi;
    for (uintptr_t p = 0x10000; p < 0x7FFF0000 && VirtualQuery(reinterpret_cast<void*>(p), &mbi, sizeof(mbi));
         p = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize) {
        const DWORD prot = mbi.Protect & 0xFF;
        if (mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) ||
            !(prot == PAGE_READWRITE || prot == PAGE_WRITECOPY || prot == PAGE_EXECUTE_READWRITE))
            continue;
        const float* f = static_cast<const float*>(mbi.BaseAddress);
        const size_t n = mbi.RegionSize / 4;
        for (size_t i = 0; i + 16 <= n && hits < 40; ++i) {
            for (int k = 0; k < 2; ++k) {
                const float* q = pat[k];
                if (!Near(f[i], q[0]) || !Near(f[i + 1], q[1]) || !Near(f[i + 2], q[2])) continue;
                int good = 3;
                while (good < 16 && Near(f[i + good], q[good])) ++good;
                if (good < 12) continue;
                const void* a = &f[i];
                if (a >= &g_shadow[0][0] && a < &g_shadow[256][0]) continue;  // our own copy
                ++hits;
                fprintf(g_dump, "  HIT %s %p %s match=%d/16 (%s)\n", k ? "T   " : "regs", a, ModuleOf(a).c_str(), good,
                        mbi.Type == MEM_IMAGE ? "image" : mbi.Type == MEM_MAPPED ? "mapped" : "private");
                const float* ctx = f + (i >= 16 ? i - 16 : 0);
                fprintf(g_dump, "    context from %p (64 floats):\n", static_cast<const void*>(ctx));
                for (int r = 0; r < 16 && ctx + r * 4 + 4 <= f + n; ++r)
                    fprintf(g_dump, "      +%03X [% .5f % .5f % .5f % .5f]\n", r * 16, ctx[r * 4], ctx[r * 4 + 1],
                            ctx[r * 4 + 2], ctx[r * 4 + 3]);
            }
        }
    }
    fprintf(g_dump, "  %d hit(s)\n", hits);
    LOG_I("recon: scan %s -> %d hit(s)", name, hits);
}

void FinishDump() {
    fprintf(g_dump, "\n== frame %u: %u draws, %zu shaders used ==\n", g_frame, g_drawsThisFrame,
            g_shadersUsedInDump.size());
    std::map<std::string, std::vector<float>> latest;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        latest = g_latest;
        fprintf(g_dump, "\nShader constant tables (camera names only):\n");
        for (const auto& [vs, info] : g_shaders) {
            if (!g_shadersUsedInDump.count(info.id)) continue;
            if (FILE* b = _wfsopen((entry::ModDir() + L"\\lhpvr-logs\\vs_" + std::to_wstring(info.id) + L".bin").c_str(), L"wb",
                                   _SH_DENYWR)) {
                fwrite(info.code.data(), 4, info.code.size(), b);
                fclose(b);
            }
            fprintf(g_dump, "  VS %d:", info.id);
            for (const auto& c : info.constants)
                if (IsCameraName(c.name)) fprintf(g_dump, " %s=c%u(x%u)", c.name.c_str(), c.registerIndex, c.registerCount);
            fprintf(g_dump, "\n");
        }
    }
    for (const char* n : {"vs_view", "projection", "viewProj"}) ScanFor(n, latest[n]);
    fclose(g_dump);
    g_dump = nullptr;
    g_dumping = false;
    LOG_I("recon: frame dump %d written", g_dumpIndex);
}

}  // namespace

void InstallDeviceHooks(IDirect3DDevice9* dev) {
    watch::SetDrawCounter([]() -> uint32_t { return g_drawsThisFrame; });
    Hook(dev, kCreateVertexShader, reinterpret_cast<void*>(&HookCreateVS), reinterpret_cast<void**>(&g_realCreateVS),
         "CreateVertexShader");
    Hook(dev, kSetVertexShader, reinterpret_cast<void*>(&HookSetVS), reinterpret_cast<void**>(&g_realSetVS),
         "SetVertexShader");
    motion_blur::SetTap(&TapVSConstF);

    Hook(dev, kDrawPrimitive, reinterpret_cast<void*>(&HookDraw), reinterpret_cast<void**>(&g_realDraw),
         "DrawPrimitive");
    Hook(dev, kDrawIndexedPrimitive, reinterpret_cast<void*>(&HookDrawIndexed),
         reinterpret_cast<void**>(&g_realDrawIndexed), "DrawIndexedPrimitive");
    Hook(dev, kSetRenderState, reinterpret_cast<void*>(&HookSetRS), reinterpret_cast<void**>(&g_realSetRS), "SetRenderState");
    Hook(dev, kSetRenderTarget, reinterpret_cast<void*>(&HookSetRT), reinterpret_cast<void**>(&g_realSetRT), "SetRenderTarget");
    Hook(dev, kSetDepthStencilSurface, reinterpret_cast<void*>(&HookSetDS), reinterpret_cast<void**>(&g_realSetDS),
         "SetDepthStencilSurface");
    Hook(dev, kClear, reinterpret_cast<void*>(&HookClear), reinterpret_cast<void**>(&g_realClear), "Clear");
    Hook(dev, kSetTexture, reinterpret_cast<void*>(&HookSetTexture), reinterpret_cast<void**>(&g_realSetTexture), "SetTexture");
    Hook(dev, kSetPixelShader, reinterpret_cast<void*>(&HookSetPS), reinterpret_cast<void**>(&g_realSetPS), "SetPixelShader");
}

void OnPresent() {
    ++g_frame;
    if (g_dumping) FinishDump();
    g_drawsThisFrame = 0;
    g_wipedCount = 0;
    watch::OnPresent();
    if (g_frame % 30 != 0) return;
    const std::wstring watchTrigger = ModFile(L"lhpvr_watch");
    if (GetFileAttributesW(watchTrigger.c_str()) != INVALID_FILE_ATTRIBUTES && !watch::Active()) {
        // Camera globals found by the PLAYTEST-0-era memory scan (build 660).
        const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        // Optional override: first line of the trigger file = hex address of a
        // camera record to watch (view.row3.x at +0x30, viewProj.m00 at +0x40).
        // Or lines "@hexaddr label" (up to 4): watch exactly those addresses.
        uintptr_t target = 0;
        uintptr_t exact[4] = {};
        static char exactLabels[4][32];
        int nExact = 0;
        if (FILE* t = _wfsopen(watchTrigger.c_str(), L"r", _SH_DENYNO)) {
            char line[64] = "";
            while (fgets(line, sizeof(line), t)) {
                if (line[0] == '@' && nExact < 4) {
                    char lab[32] = "";
                    unsigned a = 0;
                    if (sscanf_s(line + 1, "%x %31s", &a, lab, static_cast<unsigned>(sizeof(lab))) >= 1) {
                        exact[nExact] = a;
                        strcpy_s(exactLabels[nExact], lab[0] ? lab : "addr");
                        ++nExact;
                    }
                } else if (!target && !nExact) {
                    target = static_cast<uintptr_t>(strtoul(line, nullptr, 16));
                }
            }
            fclose(t);
        }
        if (nExact) {
            const char* labs[4] = {exactLabels[0], exactLabels[1], exactLabels[2], exactLabels[3]};
            DeleteFileW(watchTrigger.c_str());
            watch::Arm(exact, labs, 300);  // ~2 s: time to open a menu after arming
            return;
        }
        DeleteFileW(watchTrigger.c_str());
        uintptr_t addrs[4] = {base + 0xCD46F0 + 0x30, base + 0xCD47B0, 0, 0};
        const char* labels[4] = {"cur.view.row3.x", "cur.proj.m00", nullptr, nullptr};
        if (target) {
            addrs[0] = target + 0x30;
            addrs[1] = target + 0x40;
            addrs[2] = target + 0x00;
            labels[0] = "rec.view.row3.x";
            labels[1] = "rec.viewProj.m00";
            labels[2] = "rec.view.m00";
        }
        watch::Arm(addrs, labels, 3);
    }
    const std::wstring trigger = ModFile(L"lhpvr_dump");
    if (GetFileAttributesW(trigger.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(trigger.c_str());
    ++g_dumpIndex;
    const std::wstring path = ModFile((L"lhpvr_dump_" + std::to_wstring(g_dumpIndex) + L".txt").c_str());
    g_dump = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
    if (!g_dump) {
        LOG_E("recon: cannot write dump file");
        return;
    }
    g_dumping = true;
    g_printed.clear();
    g_shadersUsedInDump.clear();
    fprintf(g_dump, "LEGO HP VR recon frame dump %d (frame %u)\nMatrices shown as the 4 float4 registers uploaded.\n\n",
            g_dumpIndex, g_frame + 1);
    LOG_I("recon: dumping next frame to lhpvr_dump_%d.txt", g_dumpIndex);
}

bool LatestConstant(const char* name, float out[16]) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it = g_latest.find(name);
    if (it == g_latest.end()) return false;
    for (size_t i = 0; i < 16; ++i) out[i] = i < it->second.size() ? it->second[i] : 0.f;
    return true;
}

}  // namespace lhpvr::recon
