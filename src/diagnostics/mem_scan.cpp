#include "diagnostics/mem_scan.h"

#include <windows.h>

#include <share.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "render/camera_hook.h"

namespace lhpvr::mem_scan {
namespace {

struct Cand {
    uintptr_t addr;
    float v[3];
};
std::vector<Cand> g_cands;
constexpr size_t kMaxCands = 2000000;

struct Ray {
    float p[3], f[3];
    float maxOff2;
};

bool NearRay(const Ray& r, const float* v) {
    const float d0 = v[0] - r.p[0], d1 = v[1] - r.p[1], d2 = v[2] - r.p[2];
    const float t = d0 * r.f[0] + d1 * r.f[1] + d2 * r.f[2];
    if (t < 0.3f || t > 15.0f) return false;
    const float perp2 = d0 * d0 + d1 * d1 + d2 * d2 - t * t;
    return perp2 < r.maxOff2;
}

bool Finite(float x) { return x == x && x < 1e6f && x > -1e6f; }

// Reads one committed region; SEH guards against it being freed mid-scan.
void ScanRegion(const Ray& r, const unsigned char* base, size_t size) {
    __try {
        const float* f = reinterpret_cast<const float*>(base);
        const size_t n = size / 4;
        for (size_t i = 0; i + 2 < n; ++i) {
            const float* v = f + i;
            if (!Finite(v[0]) || !Finite(v[1]) || !Finite(v[2])) continue;
            if (v[0] == 0.0f && v[1] == 0.0f && v[2] == 0.0f) continue;
            if (!NearRay(r, v)) continue;
            if (g_cands.size() >= kMaxCands) return;
            Cand c;
            c.addr = reinterpret_cast<uintptr_t>(v);
            memcpy(c.v, v, sizeof(c.v));
            g_cands.push_back(c);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

bool ReadVec(uintptr_t addr, float* out) {
    __try {
        memcpy(out, reinterpret_cast<const void*>(addr), 12);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool Writable(DWORD protect) {
    if (protect & (PAGE_GUARD | PAGE_NOACCESS)) return false;
    return (protect & (PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) != 0;
}

bool CurrentRay(Ray& r, float maxOff) {
    float w[16];
    if (!camera_hook::MainCameraWorld(w)) return false;
    for (int k = 0; k < 3; ++k) {
        r.p[k] = w[12 + k];
        r.f[k] = w[8 + k];
    }
    r.maxOff2 = maxOff * maxOff;
    return true;
}

void LogCands(const char* what) {
    LOG_I("mem_scan: %s -> %u candidates", what, static_cast<unsigned>(g_cands.size()));
    const uintptr_t exe = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    for (size_t i = 0; i < g_cands.size() && i < 40; ++i) {
        const Cand& c = g_cands[i];
        MEMORY_BASIC_INFORMATION mbi{};
        VirtualQuery(reinterpret_cast<void*>(c.addr), &mbi, sizeof(mbi));
        const char* kind = reinterpret_cast<uintptr_t>(mbi.AllocationBase) == exe ? "exe" : (mbi.Type == MEM_IMAGE ? "dll" : "heap");
        LOG_I("mem_scan:   %08X (%s) = (%.3f %.3f %.3f)", static_cast<unsigned>(c.addr), kind, c.v[0], c.v[1], c.v[2]);
    }
}

void DoRay(float maxOff) {
    Ray r;
    if (!CurrentRay(r, maxOff)) {
        LOG_W("mem_scan: no main camera this frame");
        return;
    }
    g_cands.clear();
    g_cands.reserve(1 << 16);
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&OnPresent), &self);
    for (uintptr_t a = 0x10000; a < 0x7FFE0000;) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (!VirtualQuery(reinterpret_cast<void*>(a), &mbi, sizeof(mbi))) break;
        const uintptr_t next = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && Writable(mbi.Protect) && mbi.AllocationBase != self)
            ScanRegion(r, static_cast<const unsigned char*>(mbi.BaseAddress), mbi.RegionSize);
        if (next <= a) break;
        a = next;
    }
    char what[96];
    snprintf(what, sizeof(what), "ray from (%.2f %.2f %.2f) dir (%.2f %.2f %.2f)", r.p[0], r.p[1], r.p[2], r.f[0], r.f[1], r.f[2]);
    LogCands(what);
}

void DoFilter(bool wantMoved) {
    Ray r;
    const bool haveRay = CurrentRay(r, 0.8f);
    std::vector<Cand> keep;
    for (const Cand& c : g_cands) {
        float v[3];
        if (!ReadVec(c.addr, v)) continue;
        const float d0 = v[0] - c.v[0], d1 = v[1] - c.v[1], d2 = v[2] - c.v[2];
        const float d2sum = d0 * d0 + d1 * d1 + d2 * d2;
        bool ok;
        if (wantMoved)
            ok = d2sum > 0.05f * 0.05f && d2sum < 400.0f && (!haveRay || NearRay(r, v));
        else
            ok = d2sum < 1e-8f;
        if (!ok) continue;
        Cand n = c;
        memcpy(n.v, v, sizeof(n.v));
        keep.push_back(n);
    }
    g_cands.swap(keep);
    LogCands(wantMoved ? "moved" : "still");
}

}  // namespace

void OnPresent() {
    static DWORD lastPoll = 0;
    const DWORD now = GetTickCount();
    if (now - lastPoll < 250) return;
    lastPoll = now;
    if (!live_config::Get()->GetBool("dev.mem_scan")) return;
    const std::wstring path = entry::ModDir() + L"\\lhpvr_scan";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    char buf[128] = {};
    if (FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO)) {
        fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
    } else {
        return;
    }
    DeleteFileW(path.c_str());
    char cmd[16] = {};
    float arg = 0.5f;
    sscanf_s(buf, "%15s %f", cmd, static_cast<unsigned>(sizeof(cmd)), &arg);
    const std::string c = cmd;
    if (c == "ray") DoRay(arg > 0 ? arg : 0.5f);
    else if (c == "moved") DoFilter(true);
    else if (c == "still") DoFilter(false);
    else if (c == "list") LogCands("list");
    else LOG_W("mem_scan: unknown command '%s'", cmd);
}

}  // namespace lhpvr::mem_scan
