#pragma once
// dev.ex_survey: how the game creates and locks textures/buffers (sizing the
// D3D9Ex upgrade for BUG-001). Developer only; passes every call through.
struct IDirect3DDevice9;
namespace lhpvr::ex_survey {
void Install(IDirect3DDevice9* dev);  // after device creation
void OnPresent();                     // logs a tally every 10 s
}  // namespace lhpvr::ex_survey
