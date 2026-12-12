#pragma once
// vr.d3d9ex: stand-ins for D3DPOOL_MANAGED resources on the game's D3D9Ex
// device (see ex_pools.cpp).
struct IDirect3DDevice9;
namespace lhpvr::ex_pools {
bool Install(IDirect3DDevice9* dev);  // right after the Ex device is created, before any other device hook
void LogStats();
}  // namespace lhpvr::ex_pools
