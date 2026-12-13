#pragma once
// "Return To Play Area" in the game's own menu font, built on the player's PC
// from the font texture the game loads (see game_font.cpp).
namespace lhpvr::game_font {
// Called while a texture's top level is still locked, after the game filled it.
void OnTextureFilled(unsigned width, unsigned height, bool dxt5, const void* bits, int pitch);
}  // namespace lhpvr::game_font
