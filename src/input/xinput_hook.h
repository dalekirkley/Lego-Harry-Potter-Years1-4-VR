#pragma once
// Gamepad hook (xinput1_3). Stage 1: developer button injection only.
// Stage 3 will feed the Steam Frame controllers through the same hook.
#include <cstdint>
#include <string>

namespace lhpvr::xinput_hook {

bool Install();                 // only when dev.input_inject is on (needs game restart)
bool Installed();
// Queue a script (see input/press_script.h). Replaces any running script.
bool Run(const std::string& script, std::string& error);
bool Busy();                    // a script is still playing
void OnPresent();               // polls the `lhpvr_press` trigger file
unsigned PollsLastSecond();     // how often the game asks for pad state
uint16_t Buttons();             // pad 0 buttons (XINPUT_GAMEPAD_*) as the game last read them
// The game stops reading the pad in story cutscenes: read it ourselves when nobody
// has for 100 ms, so Buttons() stays current. True if it read the pad.
bool PollIfIdle();

}  // namespace lhpvr::xinput_hook
