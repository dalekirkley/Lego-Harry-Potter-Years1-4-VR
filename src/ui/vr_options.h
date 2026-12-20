#pragma once
// VR Options in the game's own pause menu (D-038, flag ui.vr_options).
//
// The pause menu is an immediate-mode menu: every frame its draw function adds
// the entries (Resume, Options, Extras..., Quit Game) one by one, and its
// control function acts on the chosen entry number. We add "VR Options" just
// before the last entry (Quit Game) and, when it is chosen, show our own rows
// in the same menu with the same cursor:
//   Supersampling (left/right), View Box (left/right), Free Camera (left/right
//   or A), Cutscenes Flat/3D Movie (left/right or A), Back (A). B also goes back to the pause menu.
// Game functions found at runtime (D-005), build 660, checked by code bytes.
#include <windows.h>
#include <xinput.h>

namespace lhpvr::vr_options {

bool Install();  // after camera_hook; needs a known build
bool Open();     // our submenu is showing now
// Called from the gamepad hook with what the game is about to see: while the
// submenu is open, takes left/right and B for itself.
void FilterPad(XINPUT_GAMEPAD& pad);

}  // namespace lhpvr::vr_options
