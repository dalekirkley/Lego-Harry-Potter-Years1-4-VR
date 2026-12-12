#pragma once
// Stage 4 (D-008 rung b): dollhouse cutaway. While the tabletop view is on,
// everything in the main scene above a level plane at Harry's height +
// render.cutaway_height (game units) is not drawn, so roofs, ceilings, beams
// and the tops of walls never hide him. Flag render.occlusion_fade.
//
// How: a D3D9 user clip plane (in clip space, because the game uses vertex
// shaders), set before each draw of the main camera's pass that writes depth.
// HUD portraits, shadow maps and full-screen effects are left alone.
struct IDirect3DDevice9;

namespace lhpvr::cutaway {

void Install(IDirect3DDevice9* dev);     // after CreateDevice (not with diagnostics.recon)
void NoteMainView(const float view[16]);  // BuildView result of the main camera (first per frame)
void OnPresent();                         // per frame: settings, plane height, counters

}  // namespace lhpvr::cutaway
