#pragma once
// Developer fast-forward: scales the game's clock (QueryPerformanceCounter,
// GetTickCount) by `dev.time_scale` so cutscenes/travel play faster during
// automated tests. Installed only when `dev.fast_forward` is on. Never for play:
// a scaled clock would also speed up head tracking once VR is in.
#include <cstdint>

namespace lhpvr::time_scale {

bool Install();
void OnPresent();  // picks up dev.time_scale changes (hot reload)

// Pure maths, unit-tested: a clock that runs `scale` times faster than `real`
// from the anchor point onwards, and never jumps when the scale changes.
struct Clock {
    int64_t realBase = 0, scaledBase = 0;
    double scale = 1.0;
    int64_t At(int64_t real) const {
        return scaledBase + static_cast<int64_t>(static_cast<double>(real - realBase) * scale);
    }
    void SetScale(int64_t realNow, double s) {
        scaledBase = At(realNow);
        realBase = realNow;
        scale = s;
    }
};

}  // namespace lhpvr::time_scale
