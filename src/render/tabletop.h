#pragma once
// Tabletop view (Stage 1, flag features.tabletop). The game world is shown as a
// diorama on a table in front of a seated viewer:
//   - the table follows the active character (smoothed, with a dead zone;
//     jumps instead of gliding when the character teleports / level changes)
//   - the table's heading is locked (taken from the game camera when the table
//     jumps), so game camera swings, shake and roll never reach the viewer
//   - with the headset (Stage 2) each frame is drawn from one eye's real pose;
//     the table is placed in the room table.preview_distance_m ahead of and
//     table.preview_height_m below the head when the headset first reports a
//     pose (and again on a SteamVR recenter or the trigger file lhpvr_recenter)
//   - without the headset the viewer's head is a fixed "preview" pose at that
//     same spot, looking at the table centre.
// HUD 3D cameras (portraits, hearts) are left alone.
namespace lhpvr::tabletop {

void OnPresent();  // once per frame, after xr_bridge::OnPresent: update table, build next view

bool Active();     // override cameras this frame?

// Lens for the coming frame when it is a headset eye: vertical FOV (radians)
// and height/width ratio. False: leave the game's own lens.
bool Lens(float& fovV, float& hOverW);

// Replace one BuildView input camera. `frameMain` is this frame's main scene
// camera as the game made it; cameras that differ from it (e.g. a pass offset
// along the view) keep their offset relative to the new camera.
void Replace(const float* gameCam, const float* frameMain, float* out);

// Re-place the table in front of the head on the next headset frame
// (controller L3+R3 held, or the trigger file lhpvr_recenter).
void RequestRecenter();

// For the stick fix: current table heading and the game camera heading.
bool Headings(float& tableYaw, float& gameYaw);

}  // namespace lhpvr::tabletop
