#pragma once
// Moving portraits (BUG-015, flag render.portraits_steady).
//
// How the game draws them (build 660, found 2026-12-13): each animated
// portrait owns a render-to-texture object (created at 0x7B5760 asking for
// 512x512, drawn by callback 0x7B5730). Every frame the engine decides how
// many pixels each such picture really needs by projecting the canvas corners
// through the current camera (0x981EA0 -> 0x981AF0) and draws only that much
// into a slot of a shared picture; the canvas then shows that slot. In the
// headset the "current camera" is an eye, so the measured size jumped about
// with your head (8 to 104 pixels wide): the painting was a blurry, sliding
// sliver. With the flag on, portrait pictures always take the engine's own
// "use the full requested size" path, so they are sharp and identical
// whatever your head does.

#include <d3d9.h>

namespace lhpvr::portraits {

bool Install();                                    // game-code hook (once, early)
void InstallDeviceHooks(IDirect3DDevice9* device);  // StretchRect (feeds the recon dump's copy log)

}  // namespace lhpvr::portraits
