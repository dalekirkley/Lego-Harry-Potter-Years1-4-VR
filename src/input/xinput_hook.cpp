#include "input/xinput_hook.h"

#include <windows.h>
#include <xinput.h>

#include <MinHook.h>
#include <share.h>

#include <atomic>
#include <cstdio>
#include <mutex>
#include <vector>

#include "core/config.h"
#include "core/time_scale.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "core/table_math.h"
#include "input/press_script.h"
#include "render/tabletop.h"

namespace lhpvr::xinput_hook {
namespace {

using GetState_t = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using GetCaps_t = DWORD(WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*);
GetState_t g_realGetState = nullptr;
std::atomic<uint16_t> g_buttons{0};  // pad 0 buttons as the game last saw them
GetCaps_t g_realGetCaps = nullptr;
bool g_installed = false;
bool g_inject = false;  // dev.input_inject: test scripts + pad 0 always connected

std::mutex g_mu;
std::vector<press::Step> g_script;
ULONGLONG g_scriptStart = 0;
uint32_t g_scriptTotal = 0;
uint32_t g_lastInjected = 0;
DWORD g_packet = 0x10000;

std::atomic<unsigned> g_polls{0}, g_pollsLastSecond{0};
DWORD g_lastSecondTick = 0;
DWORD g_lastTriggerPoll = 0;

uint32_t InjectedNow() {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_script.empty()) return 0;
    const ULONGLONG elapsed = GetTickCount64() - g_scriptStart;
    if (elapsed >= g_scriptTotal) {
        g_script.clear();
        return 0;
    }
    return press::ButtonsAt(g_script, static_cast<uint32_t>(elapsed));
}

// Tabletop: the game moves the character relative to its own camera, which
// the viewer no longer sees. Turn the left stick by the difference between the
// table heading and the game camera heading so "forward" = away from the viewer.
void RotateMoveStick(XINPUT_GAMEPAD& pad) {
    if (!live_config::Get()->GetBool("input.stick_table_relative")) return;
    float tableYaw, gameYaw;
    if (!tabletop::Headings(tableYaw, gameYaw)) return;
    float ox, oy;
    table::RotateStick(pad.sThumbLX, pad.sThumbLY, tableYaw, gameYaw, ox, oy);
    auto clamp = [](float v) -> SHORT { return static_cast<SHORT>(v > 32767.f ? 32767.f : (v < -32768.f ? -32768.f : v)); };
    pad.sThumbLX = clamp(ox);
    pad.sThumbLY = clamp(oy);
}

// Headset: hold both sticks pressed in (L3 + R3) for half a second to re-place
// the table in front of you (recenter). Edge-triggered: once per hold.
void WatchRecenterCombo(const XINPUT_GAMEPAD& pad) {
    static DWORD heldSince = 0;
    static bool fired = false;
    const WORD both = XINPUT_GAMEPAD_LEFT_THUMB | XINPUT_GAMEPAD_RIGHT_THUMB;
    if ((pad.wButtons & both) != both) {
        heldSince = 0;
        fired = false;
        return;
    }
    const DWORD now = time_scale::RealTicks();
    if (!heldSince) heldSince = now;
    if (!fired && now - heldSince >= 500) {
        fired = true;
        tabletop::RequestRecenter();
    }
}

DWORD WINAPI HookGetState(DWORD user, XINPUT_STATE* state) {
    ++g_polls;
    DWORD r = g_realGetState(user, state);
    if (user != 0 || !state) return r;
    if (!g_inject) {
        g_buttons = r == ERROR_SUCCESS ? state->Gamepad.wButtons : 0;
        if (r == ERROR_SUCCESS) {
            WatchRecenterCombo(state->Gamepad);
            RotateMoveStick(state->Gamepad);
        }
        return r;
    }
    // Pad 0 always reads as connected while injection is on, so the game never
    // sees it appear/disappear (avoids "controller disconnected" prompts).
    if (r != ERROR_SUCCESS) {
        ZeroMemory(state, sizeof(*state));
        r = ERROR_SUCCESS;
    }
    const uint32_t inj = InjectedNow();
    if (inj != g_lastInjected) {
        g_lastInjected = inj;
        ++g_packet;
    }
    state->Gamepad.wButtons |= static_cast<WORD>(inj & 0xFFFF);
    if (inj & press::kStickUp) state->Gamepad.sThumbLY = 32767;
    if (inj & press::kStickDown) state->Gamepad.sThumbLY = -32768;
    if (inj & press::kStickLeft) state->Gamepad.sThumbLX = -32768;
    if (inj & press::kStickRight) state->Gamepad.sThumbLX = 32767;
    state->dwPacketNumber += g_packet;
    g_buttons = state->Gamepad.wButtons;
    WatchRecenterCombo(state->Gamepad);
    RotateMoveStick(state->Gamepad);  // after injection, so test scripts see what a real pad would
    return r;
}

DWORD WINAPI HookGetCaps(DWORD user, DWORD flags, XINPUT_CAPABILITIES* caps) {
    DWORD r = g_realGetCaps(user, flags, caps);
    if (g_inject && user == 0 && caps && r != ERROR_SUCCESS) {
        ZeroMemory(caps, sizeof(*caps));
        caps->Type = XINPUT_DEVTYPE_GAMEPAD;
        caps->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
        caps->Gamepad.wButtons = 0xF3FF;
        r = ERROR_SUCCESS;
    }
    return r;
}

std::wstring TriggerPath() { return entry::ModDir() + L"\\lhpvr_press"; }

}  // namespace

bool Install() {
    if (g_installed) return true;
    const auto cfg = live_config::Get();
    g_inject = cfg->GetBool("dev.input_inject");
    // also needed (without injection) for the tabletop stick fix
    if (!g_inject && !cfg->GetBool("features.tabletop") && !cfg->GetBool("cutscene.fast_forward_hold")) return false;
    HMODULE xi = GetModuleHandleW(L"xinput1_3.dll");
    if (!xi) xi = LoadLibraryW(L"xinput1_3.dll");
    if (!xi) {
        LOG_E("xinput_hook: xinput1_3.dll not loaded - injection off");
        return false;
    }
    void* gs = reinterpret_cast<void*>(GetProcAddress(xi, "XInputGetState"));
    void* gc = reinterpret_cast<void*>(GetProcAddress(xi, "XInputGetCapabilities"));
    MH_STATUS s = gs ? MH_CreateHook(gs, reinterpret_cast<void*>(&HookGetState), reinterpret_cast<void**>(&g_realGetState))
                     : MH_ERROR_FUNCTION_NOT_FOUND;
    if (s == MH_OK) s = MH_EnableHook(gs);
    if (s != MH_OK) {
        LOG_E("xinput_hook: XInputGetState hook failed: %s", MH_StatusToString(s));
        return false;
    }
    if (gc && MH_CreateHook(gc, reinterpret_cast<void*>(&HookGetCaps), reinterpret_cast<void**>(&g_realGetCaps)) == MH_OK)
        MH_EnableHook(gc);
    g_installed = true;
    if (g_inject) LOG_I("xinput_hook: injection ready (drop a script in lhpvr_press)");
    else LOG_I("xinput_hook: gamepad hook ready (tabletop stick fix)");
    return true;
}

bool Installed() { return g_installed; }
uint16_t Buttons() { return g_buttons.load(); }

bool Run(const std::string& script, std::string& error) {
    std::vector<press::Step> steps;
    if (!press::Parse(script, steps, error)) return false;
    std::lock_guard<std::mutex> lock(g_mu);
    g_script = std::move(steps);
    g_scriptTotal = press::TotalMs(g_script);
    g_scriptStart = GetTickCount64();
    return true;
}

bool Busy() {
    std::lock_guard<std::mutex> lock(g_mu);
    return !g_script.empty() && GetTickCount64() - g_scriptStart < g_scriptTotal;
}

unsigned PollsLastSecond() { return g_pollsLastSecond; }

void OnPresent() {
    if (!g_installed || !g_inject) return;
    const DWORD now = GetTickCount();
    if (now - g_lastSecondTick >= 1000) {
        g_pollsLastSecond = g_polls.exchange(0);
        g_lastSecondTick = now;
    }
    if (now - g_lastTriggerPoll < 200) return;
    g_lastTriggerPoll = now;
    const std::wstring path = TriggerPath();
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    std::string text;
    if (FILE* f = _wfsopen(path.c_str(), L"rb", _SH_DENYNO)) {
        char buf[4096];
        const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        fclose(f);
        text.assign(buf, n);
    } else {
        return;  // still being written; try again next poll
    }
    DeleteFileW(path.c_str());
    for (char& c : text)
        if (c == '\r' || c == '\n') c = ' ';
    std::string err;
    if (Run(text, err))
        LOG_I("xinput_hook: playing '%s' (game polls pad %u/s)", text.c_str(), g_pollsLastSecond.load());
    else
        LOG_W("xinput_hook: press script rejected: %s", err.c_str());
}

}  // namespace lhpvr::xinput_hook
