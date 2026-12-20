#pragma once

// Camera ownership (Stage 1). Hooks the game's "build view matrix" function
// (game build 660: LEGOHarryPotter.exe 0x9368F0, cdecl
//   void BuildView(float outView[16], const float cameraWorld[16])
// found by hardware watchpoints on the camera record; see TARGET_PROFILE).
// After the game builds its view we may replace it; the game then computes
// viewProj = view * proj from our matrix, so rendering and culling follow us.
namespace lhpvr::camera_hook {

bool Install();
// Snapshot button: list every camera of the next frame (camdump) and trace
// the next few frames, whatever the settings.
void Snapshot();       // verifies the code signature first; false = not hooked (logged)
bool Installed();
bool GameLens(float& fovV, float& hOverW);  // the game's own lens (vertical FOV, height/width), before the headset's
bool UsedLens(float& fovV, float& hOverW);  // the lens the main camera last had (the headset's while in VR)
unsigned CallsLastFrame();
unsigned CamerasLastFrame();  // distinct camera objects seen last frame
// Camera count per frame once it has been steady for half a second (0 = not yet).
// Gameplay (HUD portraits shown) >= 15; title/menus/loading/cutscenes 5-10 (D-006).
unsigned StableCameras();
// The game has taken control away from the player (cutscene, menu, loading):
// the steady camera count is below 12. Gameplay shows HUD portrait cameras
// (14 in the dormitory hub, 20+ in levels); cutscenes 7, menus 7, loading 10.
bool NonInteractive();
// A story cutscene is playing (narrower than NonInteractive: not the pause
// menu, menus or loading).
bool InLevelCutscene();  // scripted event while playing: 8-9 cameras (menus 7, loading 10, gameplay 14+)
bool InIntro();          // studio logos and intro scene, before the first main menu
bool InCauldron();       // the spinning-cauldron loading screen (looks like a cutscene to InCutscene)
bool InCutscene();
unsigned StableCalls();
// The game's main scene camera (world matrix, before any override) as of the
// last completed frame; false if the last frame had none.
bool MainCameraWorld(float out[16]);
void OnPresent();

}  // namespace lhpvr::camera_hook
