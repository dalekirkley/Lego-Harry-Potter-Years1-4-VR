#include "ui/vr_options.h"

#include <MinHook.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>
#include <string>

#include "core/config.h"
#include "core/entry.h"
#include "core/time_scale.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"

namespace lhpvr::vr_options {
namespace {

// --- game code (build 660), relative to the exe base ---------------------------
// AddItem(menu, text): prints one menu line (cdecl).
constexpr uintptr_t kAddItemRva = 0x77A3C0 - 0x400000;
constexpr unsigned char kAddItemSig[16] = {0xA1, 0xD8, 0x4C, 0xF5, 0x00, 0x83, 0xB8, 0x8C,
                                           0x14, 0x00, 0x00, 0x00, 0x8B, 0x44, 0x24, 0x04};
// PauseDraw(menu): adds Resume, Options, [Extras...], [Drop Out], Quit Game (cdecl).
constexpr uintptr_t kPauseDrawRva = 0x4F1A30 - 0x400000;
constexpr unsigned char kPauseDrawSig[16] = {0x51, 0x53, 0x55, 0x56, 0x57, 0xE8, 0x36, 0x40,
                                             0x21, 0x00, 0x8B, 0x0D, 0x5C, 0x21, 0xF7, 0x00};
// PauseControl(menu): acts on the chosen entry (cdecl).
constexpr uintptr_t kPauseControlRva = 0x4F16C0 - 0x400000;
constexpr unsigned char kPauseControlSig[16] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x83, 0x7E, 0x64,
                                                0x00, 0x0F, 0x84, 0xAA, 0x02, 0x00, 0x00, 0x53};
// PrintLine(menu, text, alpha): the line printer AddItem uses; PauseDraw also
// calls it directly for some entries (cdecl).
constexpr uintptr_t kPrintLineRva = 0x62C5B0 - 0x400000;
constexpr unsigned char kPrintLineSig[16] = {0x8A, 0x44, 0x24, 0x0C, 0x83, 0xEC, 0x14, 0x3C,
                                             0x80, 0xC6, 0x44, 0x24, 0x20, 0x80, 0x77, 0x04};
constexpr uintptr_t kPauseDrawEndRva = 0x4F1D99 - 0x400000;
// Return address of PauseDraw's last AddItem call (always the Quit entry).
constexpr uintptr_t kLastItemRetRva = 0x4F1D7D - 0x400000;
constexpr unsigned char kLastItemSig[7] = {0xE8, 0x43, 0x86, 0x28, 0x00, 0x66, 0x8B};  // at ret - 5

// Menu object fields (seen at runtime; +0x0E first line, +0x8C lines added so far)
constexpr int kCursor = 0x0A;    // int16: highlighted line
constexpr int kFirst = 0x0E;     // int16
constexpr int kLast = 0x12;      // int16: last line the cursor may reach
constexpr int kSel = 0x34;       // int32: chosen line (copy of the cursor)
constexpr int kSel2 = 0x3C;      // int32: another copy of the cursor
constexpr int kLines = 0x8C;     // int32
constexpr int kChosen = 0x64;    // int32: A pressed on a line this frame

int16_t& I16(uint8_t* m, int o) { return *reinterpret_cast<int16_t*>(m + o); }
int32_t& I32(uint8_t* m, int o) { return *reinterpret_cast<int32_t*>(m + o); }

using AddItemFn = void(__cdecl*)(uint8_t*, const char*);
using MenuFn = void(__cdecl*)(uint8_t*);
using PrintLineFn = void(__cdecl*)(uint8_t*, const char*, int);
PrintLineFn g_realPrint = nullptr;
uintptr_t g_drawStart = 0, g_drawEnd = 0;
AddItemFn g_realAdd = nullptr;
MenuFn g_realDraw = nullptr;
MenuFn g_realControl = nullptr;
uintptr_t g_lastItemRet = 0;
bool g_installed = false;

bool g_inPauseDraw = false;
int g_rowsAdded = 0;           // our rows added so far in this draw
uint8_t* g_menu = nullptr;
int g_ourLine = -1;              // our entry's line number in the pause menu
std::atomic<bool> g_open{false};
uint32_t g_lastDraw = 0;         // real ms of the last pause-menu draw
bool g_dirty = false;            // values changed since the last save

enum Row {
    kRowSs, kRowWindow, kRowFree, kRowMovie, kRowDepth, kRowHud, kRowHudDist, kRowHudSize,
    kRowHand, kRowArea, kRowReset, kRowMore, kRowBack, kRowCount
};
// Two pages: more than about 7 lines run into the game's own pause screen info
constexpr int kPageLines = 7;
constexpr Row kPages[2][kPageLines] = {
    {kRowSs, kRowWindow, kRowFree, kRowMovie, kRowDepth, kRowMore, kRowBack},
    {kRowHud, kRowHudDist, kRowHudSize, kRowHand, kRowArea, kRowReset, kRowBack},
};
constexpr int kMoreLine = 5;  // kRowMore on the first page
int g_page = 0;
int RowAt(int line) { return line >= 0 && line < kPageLines ? kPages[g_page][line] : -1; }
// Reset To Defaults asks once more; moving off the row cancels
enum class Reset { kIdle, kAsk, kDone };
Reset g_reset = Reset::kIdle;

bool IsSwitch(int row) {  // two choices: A or one push changes it, no repeat while held
    return row == kRowFree || row == kRowMovie || row == kRowHud || row == kRowHand || row == kRowArea;
}

char g_text[kRowCount][48];

constexpr const char* kEntry = "VR Options";

bool FreeCamera() { return live_config::Get()->GetString("play.view") == "table"; }

bool Movie3D() { return live_config::Get()->GetBool("cutscene.screen_3d"); }

// hud.panel off (lhpvr.ini only) paints the HUD on the eyes: still "on"
bool HudOn() {
    const auto cfg = live_config::Get();
    return cfg->GetBool("hud.panel_show") || !cfg->GetBool("hud.panel");
}

bool LeftHand() { return live_config::Get()->GetString("input.dominant_hand") == "left"; }

void SaveIfDirty() {
    if (!g_dirty) return;
    g_dirty = false;
    tabletop::SaveFade();  // view box, edge and supersampling, to lhpvr.ini
}

void Close(uint8_t* m, const char* why) {
    if (!g_open.exchange(false)) return;
    g_reset = Reset::kIdle;
    g_page = 0;
    SaveIfDirty();
    if (m && g_ourLine >= 0) {
        I16(m, kCursor) = static_cast<int16_t>(g_ourLine);
        I32(m, kSel) = I32(m, kSel2) = g_ourLine;
    }
    LOG_I("vr_options: closed (%s)", why);
}

// One step of a number setting, kept on the step grid and inside lo..hi.
void Step(const char* key, float step, int dir, float lo, float hi) {
    const float now = static_cast<float>(live_config::Get()->GetFloat(key));
    float next = std::round(now / step + static_cast<float>(dir)) * step;
    next = next < lo ? lo : next > hi ? hi : next;
    if (std::fabs(next - now) < 0.001f) return;
    char v[16];
    snprintf(v, sizeof(v), "%.2f", next);
    live_config::Save({{key, v}});
}

void ResetAll() {
    float w = 2.5f, soft = 1.0f, u = 0.0f, v = 0.0f, ss = 1.0f;
    tabletop::FadeReadout(w, soft, u, v, ss);
    tabletop::ResetFade();
    tabletop::AdjustSupersampling(1.0f - ss);
    tabletop::SaveFade();
    g_dirty = false;
    const bool ok = live_config::ResetToDefaults({"play.view", "cutscene.screen_3d", "cutscene.screen_3d_strength",
                                                  "hud.panel", "hud.panel_show", "hud.panel_distance", "hud.panel_width",
                                                  "input.dominant_hand", "play.return_to_area"});
    LOG_I("vr_options: all rows reset to defaults%s", ok ? "" : " - FAILED to write lhpvr.ini");
}

void GoTo(uint8_t* m, int page, int line) {
    g_page = page;
    g_reset = Reset::kIdle;
    I16(m, kCursor) = static_cast<int16_t>(line);
    I32(m, kSel) = I32(m, kSel2) = line;
    LOG_I("vr_options: page %d", page + 1);
}

// Back or B: second page -> first page -> pause menu.
void GoBack(uint8_t* m, const char* why) {
    if (g_page && m) GoTo(m, 0, kMoreLine);
    else Close(m, why);
}

void Change(int row, int dir) {
    if (row == kRowSs) {
        tabletop::AdjustSupersampling(0.1f * static_cast<float>(dir));
        g_dirty = true;
    } else if (row == kRowWindow) {
        float w = 2.5f, soft = 1.0f, u = 0.0f, v = 0.0f, ss = 1.0f;
        tabletop::FadeReadout(w, soft, u, v, ss);
        const float target = std::round((w + 0.25f * static_cast<float>(dir)) * 4.0f) / 4.0f;
        if (w > 0.0f) tabletop::AdjustFade(target / w, 0.0f);
        g_dirty = true;
    } else if (row == kRowFree) {
        const bool on = !FreeCamera();
        live_config::Save({{"play.view", on ? "table" : "game_camera"}});
        LOG_I("vr_options: free camera %s", on ? "on (table view)" : "off (game camera)");
    } else if (row == kRowMovie) {
        const bool on = !Movie3D();
        live_config::Save({{"cutscene.screen_3d", on ? "true" : "false"}});
        LOG_I("vr_options: cutscenes %s", on ? "as a 3D movie" : "flat");
    } else if (row == kRowDepth) {
        Step("cutscene.screen_3d_strength", 0.25f, dir, 0.25f, 1.5f);
    } else if (row == kRowHud) {
        const bool on = !HudOn();
        live_config::Save({{"hud.panel", "true"}, {"hud.panel_show", on ? "true" : "false"}});
        LOG_I("vr_options: HUD %s", on ? "on" : "off");
    } else if (row == kRowHudDist) {
        Step("hud.panel_distance", 0.1f, dir, 0.6f, 4.0f);
    } else if (row == kRowHudSize) {
        Step("hud.panel_width", 0.1f, dir, 0.4f, 4.0f);
    } else if (row == kRowHand) {
        const bool left = !LeftHand();
        live_config::Save({{"input.dominant_hand", left ? "left" : "right"}});
        LOG_I("vr_options: main hand %s", left ? "left" : "right");
    } else if (row == kRowArea) {
        const bool on = !live_config::Get()->GetBool("play.return_to_area");
        live_config::Save({{"play.return_to_area", on ? "true" : "false"}});
        LOG_I("vr_options: return to play area %s", on ? "on" : "off");
    }
}

void BuildRows() {
    float w = 2.5f, soft = 1.0f, u = 0.0f, v = 0.0f, ss = 1.0f;
    tabletop::FadeReadout(w, soft, u, v, ss);
    snprintf(g_text[kRowSs], sizeof(g_text[0]), "Supersampling  %.1f", ss);
    snprintf(g_text[kRowWindow], sizeof(g_text[0]), "View Box  %.2f", w);
    snprintf(g_text[kRowFree], sizeof(g_text[0]), "Free Camera  %s", FreeCamera() ? "On" : "Off");
    snprintf(g_text[kRowMovie], sizeof(g_text[0]), "Cutscenes  %s", Movie3D() ? "3D Movie" : "Flat");
    const auto cfg = live_config::Get();
    snprintf(g_text[kRowDepth], sizeof(g_text[0]), "3D Movie Depth  %.2f", cfg->GetFloat("cutscene.screen_3d_strength"));
    snprintf(g_text[kRowHud], sizeof(g_text[0]), "HUD  %s", HudOn() ? "On" : "Off");
    snprintf(g_text[kRowHudDist], sizeof(g_text[0]), "HUD Distance  %.1f", cfg->GetFloat("hud.panel_distance"));
    snprintf(g_text[kRowHudSize], sizeof(g_text[0]), "HUD Size  %.1f", cfg->GetFloat("hud.panel_width"));
    snprintf(g_text[kRowHand], sizeof(g_text[0]), "Main Hand  %s", LeftHand() ? "Left" : "Right");
    snprintf(g_text[kRowArea], sizeof(g_text[0]), "Return To Play Area  %s", cfg->GetBool("play.return_to_area") ? "On" : "Off");
    snprintf(g_text[kRowReset], sizeof(g_text[0]), "%s", g_reset == Reset::kAsk ? "Press A Again To Reset" :
             g_reset == Reset::kDone ? "Reset Done" : "Reset To Defaults");
    snprintf(g_text[kRowMore], sizeof(g_text[0]), "HUD And Controls");
    snprintf(g_text[kRowBack], sizeof(g_text[0]), "Back");
}

void __cdecl HookAddItem(uint8_t* menu, const char* text) {
    if (g_inPauseDraw && g_open.load()) {
        // Our rows take the place of the pause entries one for one (the game's own
        // calls, only the text differs); Back always takes the last one (Quit).
        const bool last = reinterpret_cast<uintptr_t>(_ReturnAddress()) == g_lastItemRet;
        if (g_rowsAdded == 0) BuildRows();
        if (last) {
            while (g_rowsAdded < kPageLines - 1) g_realAdd(menu, g_text[RowAt(g_rowsAdded++)]);
            g_realAdd(menu, g_text[kRowBack]);
            g_rowsAdded = 0;
        } else if (g_rowsAdded < kPageLines - 1) {
            g_realAdd(menu, g_text[RowAt(g_rowsAdded++)]);
        }
        return;
    }
    if (g_inPauseDraw && reinterpret_cast<uintptr_t>(_ReturnAddress()) == g_lastItemRet) {
        g_ourLine = I32(menu, kLines) - I16(menu, kFirst);
        g_realAdd(menu, kEntry);
    }
    g_realAdd(menu, text);
}

// Entries PauseDraw prints directly (not through AddItem) are dropped too while our rows show.
void __cdecl HookPrintLine(uint8_t* menu, const char* text, int alpha) {
    const uintptr_t ret = reinterpret_cast<uintptr_t>(_ReturnAddress());
    if (g_inPauseDraw && g_open.load() && ret >= g_drawStart && ret < g_drawEnd) return;
    g_realPrint(menu, text, alpha);
}

// While our rows show, the game's draw function still runs (it sets up the
// menu), but its entries are dropped and our rows go where its last one was.
void __cdecl HookPauseDraw(uint8_t* menu) {
    g_menu = menu;
    const uint32_t now = time_scale::RealTicks();
    if (g_open.load() && now - g_lastDraw > 500) Close(menu, "pause menu was gone");
    g_lastDraw = now;
    if (!live_config::Get()->GetBool("ui.vr_options")) {
        if (g_open.load()) Close(menu, "ui.vr_options off");
        g_realDraw(menu);
        return;
    }
    if (g_open.load() && RowAt(I16(menu, kCursor)) != kRowReset) g_reset = Reset::kIdle;
    g_inPauseDraw = true;
    g_rowsAdded = 0;
    g_realDraw(menu);
    g_inPauseDraw = false;
}

void __cdecl HookPauseControl(uint8_t* menu) {
    if (!live_config::Get()->GetBool("ui.vr_options") || g_ourLine < 0) {
        g_realControl(menu);
        return;
    }
    int32_t& chosen = I32(menu, kChosen);
    int32_t& sel = I32(menu, kSel);
    if (g_open.load()) {
        if (chosen) {
            chosen = 0;
            const int row = RowAt(sel);
            if (IsSwitch(row)) Change(row, 1);
            else if (row == kRowReset) {
                if (g_reset == Reset::kAsk) ResetAll(), g_reset = Reset::kDone;
                else g_reset = Reset::kAsk;
            }
            else if (row == kRowMore) GoTo(menu, 1, 0);
            else if (row == kRowBack) GoBack(menu, "Back");
        }
        return;  // the game's own actions never run on our rows
    }
    if (chosen && sel == g_ourLine) {
        chosen = 0;
        g_open = true;
        g_dirty = false;
        I16(menu, kCursor) = 0;
        sel = I32(menu, kSel2) = 0;
        LOG_I("vr_options: opened");
        return;
    }
    if (chosen && sel > g_ourLine) {  // entries after ours (Quit Game): the game counts without ours
        const int32_t keep = sel;
        --sel;
        g_realControl(menu);
        if (sel == keep - 1) sel = keep;
        return;
    }
    g_realControl(menu);
}

bool Check(uintptr_t rva, const unsigned char* sig, size_t n, const char* name) {
    const auto* p = reinterpret_cast<const unsigned char*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + rva);
    if (IsBadReadPtr(p, n) || memcmp(p, sig, n) != 0) {
        LOG_E("vr_options: %s signature mismatch at %p - not hooking", name, p);
        return false;
    }
    return true;
}

bool HookAt(uintptr_t rva, void* detour, void** real, const char* name) {
    void* target = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + rva);
    MH_STATUS s = MH_CreateHook(target, detour, real);
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) LOG_E("vr_options: %s hook failed: %s", name, MH_StatusToString(s));
    return s == MH_OK;
}

}  // namespace

bool Install() {
    if (g_installed) return true;
    if (!entry::KnownBuild()) {
        LOG_I("vr_options: skipped (not a known game build)");
        return false;
    }
    if (!Check(kAddItemRva, kAddItemSig, sizeof(kAddItemSig), "AddItem") ||
        !Check(kPauseDrawRva, kPauseDrawSig, sizeof(kPauseDrawSig), "PauseDraw") ||
        !Check(kPauseControlRva, kPauseControlSig, sizeof(kPauseControlSig), "PauseControl") ||
        !Check(kPrintLineRva, kPrintLineSig, sizeof(kPrintLineSig), "PrintLine") ||
        !Check(kLastItemRetRva - 5, kLastItemSig, sizeof(kLastItemSig), "PauseDraw last item"))
        return false;
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    g_lastItemRet = base + kLastItemRetRva;
    g_drawStart = base + kPauseDrawRva;
    g_drawEnd = base + kPauseDrawEndRva;
    if (!HookAt(kPrintLineRva, reinterpret_cast<void*>(&HookPrintLine), reinterpret_cast<void**>(&g_realPrint), "PrintLine") ||
        !HookAt(kAddItemRva, reinterpret_cast<void*>(&HookAddItem), reinterpret_cast<void**>(&g_realAdd), "AddItem") ||
        !HookAt(kPauseDrawRva, reinterpret_cast<void*>(&HookPauseDraw), reinterpret_cast<void**>(&g_realDraw), "PauseDraw") ||
        !HookAt(kPauseControlRva, reinterpret_cast<void*>(&HookPauseControl), reinterpret_cast<void**>(&g_realControl),
                "PauseControl"))
        return false;
    g_installed = true;
    LOG_I("vr_options: VR Options entry in the pause menu ready");
    return true;
}

bool Open() { return g_open.load() && time_scale::RealTicks() - g_lastDraw < 500; }

void FilterPad(XINPUT_GAMEPAD& pad) {
    static WORD lastButtons = 0;
    static int heldDir = 0;
    static uint32_t heldSince = 0, lastRepeat = 0;
    static bool swallowB = false;  // B that closed our rows must not reach the game until let go
    if (!(pad.wButtons & XINPUT_GAMEPAD_B)) swallowB = false;
    if (!Open()) {
        lastButtons = pad.wButtons;
        heldDir = 0;
        if (swallowB) pad.wButtons &= static_cast<WORD>(~XINPUT_GAMEPAD_B);
        return;
    }
    const WORD down = static_cast<WORD>(pad.wButtons & ~lastButtons);
    lastButtons = pad.wButtons;
    int dir = 0;
    if ((pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) || pad.sThumbLX < -16000) dir = -1;
    if ((pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || pad.sThumbLX > 16000) dir = 1;
    const uint32_t now = time_scale::RealTicks();
    const int row = g_menu ? RowAt(I16(g_menu, kCursor)) : -1;
    if (dir != heldDir) {
        heldDir = dir;
        heldSince = lastRepeat = now;
        if (dir && row >= 0) Change(row, dir);
    } else if (dir && !IsSwitch(row) && now - heldSince > 400 && now - lastRepeat > 120) {
        lastRepeat = now;
        Change(row, dir);
    }
    if (down & XINPUT_GAMEPAD_B) {
        GoBack(g_menu, "B");
        swallowB = true;
    }
    // left/right and B are ours while the rows show
    pad.wButtons &= static_cast<WORD>(~(XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_B));
    pad.sThumbLX = 0;
}

}  // namespace lhpvr::vr_options
