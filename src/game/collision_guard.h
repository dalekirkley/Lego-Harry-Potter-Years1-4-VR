#pragma once
// game.collision_guard (BUG-010): the game's collision update for one object
// (build 660, LEGOHarryPotter.exe+4F3FB0) asks that object's shape for its
// world box; in the headset the shape is sometimes already deleted and the
// game crashes. The guard checks the shape is still a live game object first
// and skips that one update if it isn't (logged).
namespace lhpvr::collision_guard {
bool Install();  // known build only; checks the code bytes before hooking
}  // namespace lhpvr::collision_guard
