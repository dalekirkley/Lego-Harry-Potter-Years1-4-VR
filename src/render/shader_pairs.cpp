// Shader pair precompile (render.shader_pair_precompile).
//
// The game builds every material's shaders from generated HLSL and compiles
// them with d3dx9_41 on its render thread the first time a material is drawn
// (10-25 ms each, longer than a whole 72 Hz headset frame); results go to its
// own CachedShaders folder, so each shader stalls only once per PC. Shaders
// always come as a pair: vertexProgram (vs_3_0) then fragmentProgram (ps_3_0),
// and the pixel source differs from the vertex source only in fixed
// declaration lines. We learn those line swaps from the pairs we see (kept in
// lhpvr-shader-pairs.txt), and when the game asks for a vertex shader we start
// compiling the predicted pixel shader on a second core at the same time.
// When the game then asks for its pixel shader we hand over that result -
// only if the request is byte-for-byte what we predicted. d3dx9_41 gives
// identical output on two threads (tools/shader_bench, 680/680).
#include "render/shader_pairs.h"

#include <windows.h>
#include <unknwn.h>

#include <MinHook.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/config.h"
#include "core/time_scale.h"
#include "diagnostics/hitch_probe.h"
#include "diagnostics/log.h"

namespace lhpvr::shader_pairs {

namespace {

using Compile_t = HRESULT(WINAPI*)(const char*, UINT, const void*, void*, const char*, const char*, DWORD, void**,
                                   void**, void**);
Compile_t g_real = nullptr;
bool g_on = false;
bool g_dump = false;
const wchar_t kRulesFile[] = L"lhpvr-shader-pairs.txt";

CRITICAL_SECTION g_cs;
Rules g_rules;
std::string g_psEntry, g_psProfile;  // learned from the game's first pair
std::string g_lastVs;                // vertex source waiting for its pixel partner
bool g_haveLastVs = false;

// one background job at a time
enum class JobState { Idle, Running, Done };
struct Job {
    JobState state = JobState::Idle;
    bool abandoned = false;
    std::string src, entry, profile;
    DWORD flags = 0;
    HRESULT hr = E_FAIL;
    void *sh = nullptr, *err = nullptr, *ct = nullptr;
    double ms = 0;
} g_job;
HANDLE g_wake = nullptr, g_done = nullptr;
unsigned g_predicted = 0, g_used = 0, g_missed = 0, g_busy = 0;
double g_savedMs = 0;

void ReleaseOut(Job& j) {
    for (void** p : {&j.sh, &j.err, &j.ct})
        if (*p) {
            static_cast<IUnknown*>(*p)->Release();
            *p = nullptr;
        }
}

double NowMs() {
    static double k = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1000.0 / static_cast<double>(f.QuadPart);
    }();
    return static_cast<double>(time_scale::RealQpc()) * k;
}

DWORD WINAPI Worker(void*) {
    for (;;) {
        WaitForSingleObject(g_wake, INFINITE);
        EnterCriticalSection(&g_cs);
        if (g_job.state != JobState::Running) {
            LeaveCriticalSection(&g_cs);
            continue;
        }
        const std::string src = g_job.src, entry = g_job.entry, profile = g_job.profile;
        const DWORD flags = g_job.flags;
        LeaveCriticalSection(&g_cs);
        void *sh = nullptr, *err = nullptr, *ct = nullptr;
        const double t0 = NowMs();
        const HRESULT hr = g_real(src.data(), static_cast<UINT>(src.size()), nullptr, nullptr, entry.c_str(),
                                  profile.c_str(), flags, &sh, &err, &ct);
        EnterCriticalSection(&g_cs);
        g_job.hr = hr;
        g_job.sh = sh, g_job.err = err, g_job.ct = ct;
        g_job.ms = NowMs() - t0;
        g_job.state = JobState::Done;
        if (g_job.abandoned) {
            ReleaseOut(g_job);
            g_job.state = JobState::Idle;
        }
        SetEvent(g_done);
        LeaveCriticalSection(&g_cs);
    }
}

void SaveRules() {  // caller holds g_cs
    FILE* f = nullptr;
    if (_wfopen_s(&f, kRulesFile, L"wb") != 0 || !f) return;
    fprintf(f, "LHPVR shader pairs v1 - learned by the VR mod; safe to delete\n%s\n%s\n", g_psEntry.c_str(),
            g_psProfile.c_str());
    for (const auto& r : g_rules) fprintf(f, "%s\n%s\n", r.first.c_str(), r.second.c_str());
    fclose(f);
}

void LoadRules() {
    FILE* f = nullptr;
    if (_wfopen_s(&f, kRulesFile, L"rb") != 0 || !f) return;
    std::string all;
    char buf[16384];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, n);
    fclose(f);
    std::vector<std::string> lines;
    SplitLines(all, lines);
    if (lines.size() < 3 || lines[0].rfind("LHPVR shader pairs v1", 0) != 0) return;
    g_psEntry = lines[1];
    g_psProfile = lines[2];
    for (size_t i = 3; i + 1 < lines.size(); i += 2) g_rules[lines[i]] = lines[i + 1];
}

// game thread, before the vertex compile: start its pixel partner
void StartPrediction(const std::string& vs, DWORD flags) {
    if (g_rules.empty() || g_psEntry.empty()) return;
    if (g_job.state == JobState::Running) {
        ++g_busy;
        return;
    }
    if (g_job.state == JobState::Done) {  // an earlier prediction nobody asked for
        ReleaseOut(g_job);
        g_job.state = JobState::Idle;
    }
    std::string ps;
    if (!Predict(vs, g_rules, ps)) return;
    g_job.src = std::move(ps);
    g_job.entry = g_psEntry;
    g_job.profile = g_psProfile;
    g_job.flags = flags;
    g_job.abandoned = false;
    g_job.state = JobState::Running;
    ResetEvent(g_done);
    ++g_predicted;
    SetEvent(g_wake);
}

// game thread, pixel request: take the prediction if it is exactly this
bool TakePrediction(const char* src, UINT len, const char* fn, const char* prof, DWORD fl, void** sh, void** err,
                    void** ct, HRESULT& hr) {
    EnterCriticalSection(&g_cs);
    if (g_job.state == JobState::Idle || g_job.abandoned) {
        LeaveCriticalSection(&g_cs);
        return false;
    }
    const bool match = g_job.flags == fl && g_job.src.size() == len && g_job.entry == fn && g_job.profile == prof &&
                       memcmp(g_job.src.data(), src, len) == 0;
    if (!match) {
        ++g_missed;
        if (g_job.state == JobState::Running) g_job.abandoned = true;
        else {
            ReleaseOut(g_job);
            g_job.state = JobState::Idle;
        }
        LeaveCriticalSection(&g_cs);
        return false;
    }
    while (g_job.state == JobState::Running) {
        LeaveCriticalSection(&g_cs);
        WaitForSingleObject(g_done, 1000);
        EnterCriticalSection(&g_cs);
    }
    hr = g_job.hr;
    auto give = [](void** dst, void*& v) {
        if (dst) *dst = v;
        else if (v) static_cast<IUnknown*>(v)->Release();
        v = nullptr;
    };
    give(sh, g_job.sh);
    give(err, g_job.err);
    give(ct, g_job.ct);
    g_job.state = JobState::Idle;
    ++g_used;
    g_savedMs += g_job.ms;
    LeaveCriticalSection(&g_cs);
    return true;
}

HRESULT WINAPI HookCompile(const char* src, UINT len, const void* defs, void* inc, const char* fn, const char* prof,
                           DWORD fl, void** sh, void** err, void** ct) {
    const double t0 = NowMs();
    const bool plain = g_on && src && fn && prof && !defs && !inc;  // no #defines / include callbacks to replay
    const bool isVs = plain && strncmp(prof, "vs_", 3) == 0;
    const bool isPs = plain && strncmp(prof, "ps_", 3) == 0;
    if (isVs) {
        EnterCriticalSection(&g_cs);
        g_lastVs.assign(src, len);
        g_haveLastVs = true;
        StartPrediction(g_lastVs, fl);
        LeaveCriticalSection(&g_cs);
    }
    HRESULT hr = E_FAIL;
    bool served = isPs && TakePrediction(src, len, fn, prof, fl, sh, err, ct, hr);
    if (!served) hr = g_real(src, len, defs, inc, fn, prof, fl, sh, err, ct);
    const double ms = NowMs() - t0;
    if (isPs) {
        EnterCriticalSection(&g_cs);
        if (g_haveLastVs) {
            if (g_psEntry.empty()) {
                g_psEntry = fn;
                g_psProfile = prof;
            }
            if (Learn(g_lastVs, std::string(src, len), g_rules) > 0) SaveRules();
            g_haveLastVs = false;
        }
        LeaveCriticalSection(&g_cs);
    }
    hitch_probe::NoteCompile(ms, prof);
    if (g_dump) hitch_probe::DumpCompile(src, len, defs, fn, prof, fl, ms, hr);
    return hr;
}

}  // namespace

void Install() {
    if (g_real) return;
    const auto cfg = live_config::Get();
    g_on = cfg->GetBool("render.shader_pair_precompile");
    g_dump = cfg->GetBool("dev.shader_dump");
    // the hook also feeds the stutter probe, so it goes in whenever either wants it
    if (!g_on && !g_dump && !cfg->GetBool("diagnostics.hitch_probe")) return;
    HMODULE dx = GetModuleHandleW(L"d3dx9_41.dll");
    void* target = dx ? reinterpret_cast<void*>(GetProcAddress(dx, "D3DXCompileShader")) : nullptr;
    if (!target) {
        g_on = false;  // nothing set up: OnPresent must stay out
        LOG_I("shader_pairs: d3dx9_41 not loaded - off");
        return;
    }
    InitializeCriticalSection(&g_cs);
    if (g_on) {
        LoadRules();
        g_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        g_done = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        HANDLE t = CreateThread(nullptr, 0, &Worker, nullptr, 0, nullptr);
        if (t) {
            SetThreadPriority(t, THREAD_PRIORITY_ABOVE_NORMAL);
            CloseHandle(t);
        } else {
            g_on = false;
        }
    }
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookCompile), reinterpret_cast<void**>(&g_real));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) {
        LOG_E("shader_pairs: hook failed (%d)", static_cast<int>(s));
        g_on = false;
        return;
    }
    LOG_I("shader_pairs: %s (%zu learned line swaps)", g_on ? "on - pixel shaders compile alongside their vertex shaders"
                                                             : "off (compile timing only)",
          g_rules.size());
}

void OnPresent() {
    if (!g_on) return;
    static DWORD last = GetTickCount();
    const DWORD now = GetTickCount();
    if (now - last < 10000) return;
    last = now;
    EnterCriticalSection(&g_cs);
    if (g_predicted || g_missed)
        LOG_I("shader_pairs: last 10 s %u pixel shaders predicted, %u used, %u mispredicted, %u skipped (busy); "
              "~%.0f ms of compiling moved off the game thread",
              g_predicted, g_used, g_missed, g_busy, g_savedMs);
    g_predicted = g_used = g_missed = g_busy = 0;
    g_savedMs = 0;
    LeaveCriticalSection(&g_cs);
}

}  // namespace lhpvr::shader_pairs
