#pragma once
// Tiny "button press script" used by developer tools to drive the game through
// the gamepad hook (menus, cutscene skips) without anyone at the keyboard.
//
// Syntax: tokens separated by spaces, commas, semicolons or newlines.
//   a  b  x  y  start  back  up  down  left  right  lb  rb  ls  rs
//   a+b          press together
//   start:400    hold for 400 ms (default 120 ms)
//   wait:1500    pause 1500 ms (every press is also followed by a 150 ms gap)
// Unknown tokens make Parse fail (error names the token).
#include <cstdint>
#include <string>
#include <vector>

namespace lhpvr::press {

struct Step {
    uint16_t buttons = 0;  // XINPUT_GAMEPAD_* mask; 0 = wait
    uint32_t ms = 0;
};

bool Parse(const std::string& text, std::vector<Step>& out, std::string& error);

uint32_t TotalMs(const std::vector<Step>& steps);

// Buttons held at `elapsedMs` after the script started (0 when finished or waiting).
uint16_t ButtonsAt(const std::vector<Step>& steps, uint32_t elapsedMs);

uint16_t ButtonMask(const std::string& name);  // 0 if unknown

constexpr uint32_t kDefaultHoldMs = 120;
constexpr uint32_t kGapMs = 150;

}  // namespace lhpvr::press
