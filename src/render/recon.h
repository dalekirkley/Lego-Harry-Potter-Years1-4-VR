#pragma once
#include <d3d9.h>

// Stage 1 recon (flag diagnostics.recon, default off). Development tool:
//  - reads each vertex shader's constant table (names -> c# registers)
//  - keeps a shadow copy of all vertex shader constants
//  - when the file `lhpvr_dump` appears in the game folder: writes one frame's
//    camera matrices per draw to lhpvr_dump_<n>.txt, then scans the game's
//    memory for its CPU copy of the view/projection matrices.
namespace lhpvr::recon {

void InstallDeviceHooks(IDirect3DDevice9* device);  // once, from CreateDevice
void OnPresent();                                   // once per frame, before the real Present
void NoteStretch(IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst, const RECT* dr, int filter);  // dump log (from portraits)

// Latest value of a named VS constant seen this session (e.g. "vs_view").
// Fills `out` with registerCount*4 floats (max 16). False if never seen.
bool LatestConstant(const char* name, float out[16]);

}  // namespace lhpvr::recon
