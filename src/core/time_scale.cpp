#include "core/time_scale.h"

#include <windows.h>

#include <MinHook.h>

#include <atomic>

#include "core/config.h"
#include "diagnostics/log.h"

namespace lhpvr::time_scale {
namespace {

using QPC_t = BOOL(WINAPI*)(LARGE_INTEGER*);
using GTC_t = DWORD(WINAPI*)();
QPC_t g_realQpc = nullptr;
GTC_t g_realGtc = nullptr;
bool g_installed = false;

SRWLOCK g_lock = SRWLOCK_INIT;
Clock g_qpc, g_gtc;
std::atomic<double> g_wanted{1.0};
std::atomic<double> g_hold{1.0};
double g_applied = 1.0;

void ApplyIfChanged() {
    const double want = g_wanted.load();
    if (want == g_applied) return;
    LARGE_INTEGER q;
    g_realQpc(&q);
    const int64_t t = g_realGtc();
    g_qpc.SetScale(q.QuadPart, want);
    g_gtc.SetScale(t, want);
    g_applied = want;
}

BOOL WINAPI HookQpc(LARGE_INTEGER* out) {
    if (!out) return g_realQpc(out);
    LARGE_INTEGER real;
    const BOOL ok = g_realQpc(&real);
    AcquireSRWLockExclusive(&g_lock);
    ApplyIfChanged();
    out->QuadPart = g_qpc.At(real.QuadPart);
    ReleaseSRWLockExclusive(&g_lock);
    return ok;
}

DWORD WINAPI HookGtc() {
    const DWORD real = g_realGtc();
    AcquireSRWLockExclusive(&g_lock);
    ApplyIfChanged();
    // GetTickCount wraps at 2^32 ms; track it as 64-bit relative to the anchor.
    const int64_t r = g_gtc.realBase + static_cast<int32_t>(real - static_cast<DWORD>(g_gtc.realBase));
    const DWORD out = static_cast<DWORD>(g_gtc.At(r));
    ReleaseSRWLockExclusive(&g_lock);
    return out;
}

bool HookApi(const char* name, void* detour, void** original) {
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    void* target = k ? reinterpret_cast<void*>(GetProcAddress(k, name)) : nullptr;
    if (!target) return false;
    return MH_CreateHook(target, detour, original) == MH_OK && MH_EnableHook(target) == MH_OK;
}

}  // namespace

bool Install() {
    if (g_installed) return true;
    const auto cfg = live_config::Get();
    if (!cfg->GetBool("dev.fast_forward") && !cfg->GetBool("cutscene.fast_forward_hold")) return false;
    // Anchor both clocks at "now" with scale 1 before anything reads them.
    g_realQpc = reinterpret_cast<QPC_t>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "QueryPerformanceCounter"));
    g_realGtc = reinterpret_cast<GTC_t>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetTickCount"));
    LARGE_INTEGER q;
    g_realQpc(&q);
    g_qpc = {q.QuadPart, q.QuadPart, 1.0};
    g_gtc = {static_cast<int64_t>(g_realGtc()), static_cast<int64_t>(g_realGtc()), 1.0};
    if (!HookApi("QueryPerformanceCounter", reinterpret_cast<void*>(&HookQpc), reinterpret_cast<void**>(&g_realQpc)) ||
        !HookApi("GetTickCount", reinterpret_cast<void*>(&HookGtc), reinterpret_cast<void**>(&g_realGtc))) {
        LOG_E("time_scale: clock hooks failed - fast-forward off");
        return false;
    }
    g_installed = true;
    LOG_I("time_scale: game clock hooks ready (dev fast-forward %s, hold-to-fast-forward %s)",
          cfg->GetBool("dev.fast_forward") ? "on" : "off", cfg->GetBool("cutscene.fast_forward_hold") ? "on" : "off");
    return true;
}

void OnPresent() {
    if (!g_installed) return;
    const auto cfg = live_config::Get();
    double s = cfg->GetBool("dev.fast_forward") ? cfg->GetFloat("dev.time_scale") : 1.0;
    if (g_hold.load() > 1.0) s = g_hold.load();
    if (s != g_wanted.load()) {
        g_wanted = s;
        LOG_I("time_scale: game clock x%.2f", s);
    }
}

void SetHoldScale(double s) { g_hold = s; }
double Applied() { return g_applied; }

int64_t RealQpc() {
    LARGE_INTEGER q;
    if (g_realQpc) g_realQpc(&q);
    else QueryPerformanceCounter(&q);
    return q.QuadPart;
}

uint32_t RealTicks() { return g_realGtc ? g_realGtc() : GetTickCount(); }

}  // namespace lhpvr::time_scale
