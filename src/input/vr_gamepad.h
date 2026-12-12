#pragma once
// Stage 3: VR controllers -> a virtual Xbox gamepad (header-only, unit-tested).
//
// The game only understands a gamepad, so each controller frame from the host
// becomes one XINPUT_GAMEPAD. Right-handed layout (Touch/Index/Steam Frame
// style; the off-hand is the left hand):
//   off-hand stick -> left stick (walk)     dominant stick -> right stick
//   dominant A/B   -> A (jump) / B          off-hand X/Y  -> X / Y (switch)
//   dominant trigger -> RT, off trigger -> LT, dominant grip -> RB, off grip -> LB
//   either menu button -> Start (pause)     stick clicks -> L3 / R3
// Left-handed (input.dominant_hand = left, the default) mirrors every binding
// once, with fear-vr's MirrorInputHandedness: walk on the right stick, A/B on
// the left controller.
//
// Menu mode (input.menu_either_hand, outside gameplay): the off-hand face
// buttons also act as A / B instead of X / Y, and either stick navigates as
// the left stick. PLAYTEST-3 showed the mirrored layout sends a right-hander's
// habit (right lower button to confirm) to X, which menus ignore.
#include <windows.h>
#include <xinput.h>

#include <cmath>

#include "input_state.h"  // fear-vr (MIT): MirrorInputHandedness
#include "protocol.h"

namespace lhpvr::vr_gamepad {

constexpr float kGripOn = 0.6f;

inline SHORT Axis(float v) {
    if (!(v == v)) return 0;
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return static_cast<SHORT>(std::lround(v * 32767.0f));
}

inline BYTE Trigger(float v) {
    if (!(v == v) || v <= 0.0f) return 0;
    if (v >= 1.0f) return 255;
    return static_cast<BYTE>(std::lround(v * 255.0f));
}

inline XINPUT_GAMEPAD Map(FearVrInputState s, bool leftHanded, bool menu = false) {
    if (leftHanded) fearvr::MirrorInputHandedness(s);  // now RIGHT = dominant hand
    XINPUT_GAMEPAD p{};
    p.sThumbLX = Axis(s.moveX);
    p.sThumbLY = Axis(s.moveY);
    p.sThumbRX = Axis(s.turnX);
    p.sThumbRY = Axis(s.turnY);
    const uint32_t b = s.buttons;
    if (b & FEARVR_IB_RIGHT_PRIMARY) p.wButtons |= XINPUT_GAMEPAD_A;
    if (b & FEARVR_IB_RIGHT_SECONDARY) p.wButtons |= XINPUT_GAMEPAD_B;
    if (b & FEARVR_IB_LEFT_PRIMARY) p.wButtons |= menu ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_X;
    if (b & FEARVR_IB_LEFT_SECONDARY) p.wButtons |= menu ? XINPUT_GAMEPAD_B : XINPUT_GAMEPAD_Y;
    if (b & (FEARVR_IB_LEFT_MENU | FEARVR_IB_RIGHT_MENU)) p.wButtons |= XINPUT_GAMEPAD_START;
    if (b & FEARVR_IB_LEFT_STICK) p.wButtons |= XINPUT_GAMEPAD_LEFT_THUMB;
    if (b & FEARVR_IB_RIGHT_STICK) p.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;
    if (s.squeeze[FEARVR_HAND_LEFT] >= kGripOn) p.wButtons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
    if (s.squeeze[FEARVR_HAND_RIGHT] >= kGripOn) p.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;
    p.bLeftTrigger = Trigger(s.trigger[FEARVR_HAND_LEFT]);
    p.bRightTrigger = Trigger(s.trigger[FEARVR_HAND_RIGHT]);
    if (menu) {
        const auto mag = [](SHORT x, SHORT y) { return static_cast<long>(x) * x + static_cast<long>(y) * y; };
        if (mag(p.sThumbRX, p.sThumbRY) > mag(p.sThumbLX, p.sThumbLY)) p.sThumbLX = p.sThumbRX, p.sThumbLY = p.sThumbRY;
        p.sThumbRX = p.sThumbRY = 0;
    }
    return p;
}

// A real gamepad and the VR controllers together: buttons add up, each
// trigger and stick takes whichever is pushed further.
inline XINPUT_GAMEPAD Merge(const XINPUT_GAMEPAD& a, const XINPUT_GAMEPAD& b) {
    XINPUT_GAMEPAD o = a;
    o.wButtons = static_cast<WORD>(a.wButtons | b.wButtons);
    o.bLeftTrigger = a.bLeftTrigger > b.bLeftTrigger ? a.bLeftTrigger : b.bLeftTrigger;
    o.bRightTrigger = a.bRightTrigger > b.bRightTrigger ? a.bRightTrigger : b.bRightTrigger;
    const auto mag = [](SHORT x, SHORT y) { return static_cast<long>(x) * x + static_cast<long>(y) * y; };
    if (mag(b.sThumbLX, b.sThumbLY) > mag(a.sThumbLX, a.sThumbLY)) o.sThumbLX = b.sThumbLX, o.sThumbLY = b.sThumbLY;
    if (mag(b.sThumbRX, b.sThumbRY) > mag(a.sThumbRX, a.sThumbRY)) o.sThumbRX = b.sThumbRX, o.sThumbRY = b.sThumbRY;
    return o;
}

// Game rumble (two motors) -> controller rumble. Heavy left motor -> off-hand,
// light right motor -> dominant hand; returned as physical FEARVR_HAND_MASK_*.
inline uint32_t RumbleHands(WORD leftMotor, WORD rightMotor, bool leftHanded, float& amplitude) {
    uint32_t off = leftHanded ? FEARVR_HAND_MASK_RIGHT : FEARVR_HAND_MASK_LEFT;
    uint32_t dom = leftHanded ? FEARVR_HAND_MASK_LEFT : FEARVR_HAND_MASK_RIGHT;
    uint32_t mask = 0;
    if (leftMotor) mask |= off;
    if (rightMotor) mask |= dom;
    const WORD m = leftMotor > rightMotor ? leftMotor : rightMotor;
    amplitude = static_cast<float>(m) / 65535.0f;
    return mask;
}

}  // namespace lhpvr::vr_gamepad
