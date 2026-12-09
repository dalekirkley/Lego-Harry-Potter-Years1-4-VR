#pragma once
// Tabletop view (Stage 1, flag features.tabletop). The game world is shown as a
// diorama on a table in front of a seated viewer:
//   - the table follows the active character (smoothed, with a dead zone;
//     jumps instead of gliding when the character teleports / level changes)
//   - the table's heading is locked (taken from the game camera when the table
//     jumps), so game camera swings, shake and roll never reach the viewer
//   - until the headset is wired up (Stage 2) the viewer's head is a fixed
//     "preview" pose: table.preview_distance_m back, table.preview_height_m up,
//     looking at the table centre.
// HUD 3D cameras (portraits, hearts) are left alone.
namespace lhpvr::tabletop {

void OnPresent();  // once per frame: read character position, update table, build next view

bool Active();     // override cameras this frame?

// Replace one BuildView input camera. `frameMain` is this frame's main scene
// camera as the game made it; cameras that differ from it (e.g. a pass offset
// along the view) keep their offset relative to the new camera.
void Replace(const float* gameCam, const float* frameMain, float* out);

// For the stick fix: current table heading and the game camera heading.
bool Headings(float& tableYaw, float& gameYaw);

}  // namespace lhpvr::tabletop
