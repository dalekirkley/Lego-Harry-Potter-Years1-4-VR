#pragma once
// Adjusts the game's own settings file (pcconfig.txt) for VR before the game
// reads it: depth of field off (render.no_depth_of_field) and the game's
// Vibration option on (input.game_vibration), motion blur off
// (render.no_motion_blur). The player's own values are kept
// in lhpvr-game-settings.txt and put back when a flag is turned off, the mod
// is switched off (features.vr_enabled = false) or safe mode is on.
#include <windows.h>

namespace lhpvr::game_settings {

// From DllMain (the game reads pcconfig.txt before our normal start-up runs).
// Uses only plain Windows file calls, which are safe under the loader lock.
void ApplyEarly(HMODULE self);

// After the log is open: writes what ApplyEarly did.
void LogResult();

// vr.render_resolution = steamvr: the picture size the game was given (SteamVR's
// recommendation x vr.supersampling, 16:9). False when another size is in use.
bool VrPictureSize(unsigned& w, unsigned& h);

}  // namespace lhpvr::game_settings
