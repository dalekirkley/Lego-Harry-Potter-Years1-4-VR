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

constexpr unsigned kGameplayCameras = 15;  // D-006: gameplay 20, everything else 5-10
bool g_active = false;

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
        const bool held = (xinput_hook::Buttons() & ButtonMask(cfg->GetString("cutscene.fast_forward_button"))) != 0;
        const unsigned cams = camera_hook::StableCameras();
        const bool notGameplay = cams != 0 && cams < kGameplayCameras && camera_hook::CamerasLastFrame() < kGameplayCameras;
        want = held && notGameplay;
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
