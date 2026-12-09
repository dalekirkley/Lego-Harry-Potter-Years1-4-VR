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
#include "diagnostics/log.h"
#include "diagnostics/watch.h"
#include "render/ctab.h"

namespace lhpvr::recon {
namespace {

// IDirect3DDevice9 vtable slots (d3d9.h declaration order)
constexpr int kDrawPrimitive = 81;
constexpr int kDrawIndexedPrimitive = 82;
constexpr int kCreateVertexShader = 91;
constexpr int kSetVertexShader = 92;
constexpr int kSetVertexShaderConstantF = 94;

using DrawPrimitive_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, UINT, UINT);
using DrawIndexedPrimitive_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT,
                                                           UINT, UINT);
using CreateVertexShader_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const DWORD*, IDirect3DVertexShader9**);
using SetVertexShader_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DVertexShader9*);
using SetVSConstF_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, UINT, const float*, UINT);

DrawPrimitive_t g_realDraw = nullptr;
DrawIndexedPrimitive_t g_realDrawIndexed = nullptr;
CreateVertexShader_t g_realCreateVS = nullptr;
SetVertexShader_t g_realSetVS = nullptr;
SetVSConstF_t g_realSetVSConstF = nullptr;

struct ShaderInfo {
    int id = 0;
    std::vector<ShaderConstant> constants;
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

HRESULT STDMETHODCALLTYPE HookDraw(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, UINT start, UINT count) {
    OnDraw("DP", count);
    return g_realDraw(d, t, start, count);
}

HRESULT STDMETHODCALLTYPE HookDrawIndexed(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT base, UINT minIdx, UINT nv,
                                          UINT start, UINT count) {
    OnDraw("DIP", count);
    return g_realDrawIndexed(d, t, base, minIdx, nv, start, count);
}

HRESULT STDMETHODCALLTYPE HookCreateVS(IDirect3DDevice9* d, const DWORD* code, IDirect3DVertexShader9** out) {
    const HRESULT hr = g_realCreateVS(d, code, out);
    if (SUCCEEDED(hr) && out && *out && code) {
        const size_t size = ShaderBytecodeSize(reinterpret_cast<const uint32_t*>(code), 1 << 20);
        ShaderInfo info;
        info.constants = ParseShaderConstantTable(reinterpret_cast<const uint32_t*>(code), size);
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

HRESULT STDMETHODCALLTYPE HookSetVSConstF(IDirect3DDevice9* d, UINT start, const float* data, UINT count) {
    if (data && start < 256) {
        const UINT n = std::min<UINT>(count, 256 - start);
        memcpy(&g_shadow[start][0], data, n * 16);
    }
    return g_realSetVSConstF(d, start, data, count);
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
    Hook(dev, kSetVertexShaderConstantF, reinterpret_cast<void*>(&HookSetVSConstF),
         reinterpret_cast<void**>(&g_realSetVSConstF), "SetVertexShaderConstantF");
    Hook(dev, kDrawPrimitive, reinterpret_cast<void*>(&HookDraw), reinterpret_cast<void**>(&g_realDraw),
         "DrawPrimitive");
    Hook(dev, kDrawIndexedPrimitive, reinterpret_cast<void*>(&HookDrawIndexed),
         reinterpret_cast<void**>(&g_realDrawIndexed), "DrawIndexedPrimitive");
}

void OnPresent() {
    ++g_frame;
    if (g_dumping) FinishDump();
    g_drawsThisFrame = 0;
    watch::OnPresent();
    if (g_frame % 30 != 0) return;
    const std::wstring watchTrigger = ModFile(L"lhpvr_watch");
    if (GetFileAttributesW(watchTrigger.c_str()) != INVALID_FILE_ATTRIBUTES && !watch::Active()) {
        // Camera globals found by the PLAYTEST-0-era memory scan (build 660).
        const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        // Optional override: first line of the trigger file = hex address of a
        // camera record to watch (view.row3.x at +0x30, viewProj.m00 at +0x40).
        uintptr_t target = 0;
        if (FILE* t = _wfsopen(watchTrigger.c_str(), L"r", _SH_DENYNO)) {
            char line[64] = "";
            if (fgets(line, sizeof(line), t)) target = static_cast<uintptr_t>(strtoul(line, nullptr, 16));
            fclose(t);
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
