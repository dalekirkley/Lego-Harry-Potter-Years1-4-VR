#pragma once
// Sleep watch (diagnostics, BUG-008): see sleep_watch.cpp.
namespace lhpvr::sleep_watch {
void Install();        // after the device is made, on the drawing thread
double TakeSleptMs();  // drawing thread: ms the game slept since the last call
}  // namespace lhpvr::sleep_watch
