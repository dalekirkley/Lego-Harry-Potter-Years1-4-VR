#include "input/cutscene_ff.h"

#include <windows.h>
#include <xinput.h>

#include <cstring>
#include <string>

#include "core/config.h"
#include "core/time_scale.h"
#include "diagnostics/log.h"
#include "input/xinput_hook.h"
#include "render/camera_hook.h"

namespace lhpvr::cutscene_ff {
namespace {

bool g_active = false;
bool g_hadControl = false;   // gameplay seen since the game started

// In-level cutscenes (scripted events while playing): 16 views / 8 cameras (user's log
// 2026-12-16, PLAYTEST-8i: "it does not fast forward during in game cutscenes"). The
// menus are 16/7 and 17/7, loading 16/10, so 8-9 cameras is neither.
bool InLevelCutscene() {
    const unsigned cams = camera_hook::StableCameras(), now = camera_hook::CamerasLastFrame();
    return cams >= 8 && cams <= 9 && now >= 8 && now <= 9;
}
unsigned g_lastCalls = 0, g_lastCams = 0;

WORD ButtonMask(const std::string& name) {
    if (name == "b") return XINPUT_GAMEPAD_B;
    if (name == "x") return XINPUT_GAMEPAD_X;
    if (name == "y") return XINPUT_GAMEPAD_Y;
    if (name == "back") return XINPUT_GAMEPAD_BACK;
    if (name == "lb") return XINPUT_GAMEPAD_LEFT_SHOULDER;
    if (name == "rb") return XINPUT_GAMEPAD_RIGHT_SHOULDER;
    return XINPUT_GAMEPAD_A;
}

}  // namespace

void OnPresent() {
    const auto cfg = live_config::Get();
    bool want = false;
    if (cfg->GetBool("cutscene.fast_forward_hold") && xinput_hook::Installed()) {
        // Story cutscenes: the game does not read the pad (PLAYTEST-8f: A held, nothing
        // logged), so its last reading would be stale - read it ourselves.
        static bool noted = false;
        if (xinput_hook::PollIfIdle() && !noted) {
            noted = true;
            LOG_I("cutscene_ff: the game stopped reading the controller (%u views / %u cameras) - reading it for fast-forward",
                  camera_hook::StableCalls(), camera_hook::StableCameras());
        }
        const bool held = (xinput_hook::Buttons() & ButtonMask(cfg->GetString("cutscene.fast_forward_button"))) != 0;
        // story_only (default): only story cutscenes (their camera pattern) after the player has had
        // control once - not the opening intro, title, menus or the loading cauldron, where the same
        // button selects things.
        want = held && (cfg->GetBool("cutscene.fast_forward_story_only")
                            ? g_hadControl && (camera_hook::InCutscene() || InLevelCutscene())
                            : camera_hook::NonInteractive());
    }
    const unsigned calls = camera_hook::StableCalls(), cams = camera_hook::StableCameras();
    if (cams >= 12) g_hadControl = true;  // gameplay shows 14+ cameras (HUD portraits)
    if (calls != g_lastCalls || cams != g_lastCams) {
        g_lastCalls = calls, g_lastCams = cams;
        if (cams) LOG_I("cutscene_ff: game screen pattern %u views / %u cameras (%s)", calls, cams,
                        camera_hook::InCutscene() ? "story cutscene" : InLevelCutscene() ? "in-level cutscene" : cams >= 12 ? "gameplay" : "menu, loading or other");
    }
    if (want != g_active) {
        g_active = want;
        LOG_I("cutscene_ff: %s (cameras/frame %u)", want ? "fast-forward ON" : "fast-forward off",
              camera_hook::CamerasLastFrame());
    }
    time_scale::SetHoldScale(want ? cfg->GetFloat("cutscene.fast_forward_speed") : 1.0);
}

bool Active() { return g_active; }

}  // namespace lhpvr::cutscene_ff
