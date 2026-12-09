#pragma once
// Tabletop view math (Stage 1). Pure functions, unit-tested; no game access.
//
// Game coordinates: Direct3D left-handed, +Y up. A camera "world matrix" is
// row-major 4x4: row0 = right, row1 = up, row2 = forward, row3 = position.
// Yaw is the heading about +Y: forward = (sin yaw, 0, cos yaw).
//
// Table space: metres, origin at the table centre on its surface, axes turned
// by the table's yaw. The game world sits on the table shrunk by `scale`
// (metres per game unit; 0.1 makes a minifig ~4 cm, like real LEGO).
#include <cmath>

namespace lhpvr::table {

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

inline Vec3 Sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 Add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 Mul(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Len(Vec3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }

// Heading of a camera world matrix (from its forward row).
inline float YawOf(const float* camWorld) { return std::atan2(camWorld[8], camWorld[10]); }

// Turn a horizontal vector by `yaw` (same rotation that turns +Z into forward(yaw)).
inline Vec3 RotateYaw(Vec3 v, float yaw) {
    const float c = std::cos(yaw), s = std::sin(yaw);
    return {v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
}

// Camera world matrix from heading, pitch (positive = looking down) and position.
inline void CameraWorld(float* out, float yaw, float pitch, Vec3 pos) {
    const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
    const float m[16] = {cy,      0,     -sy,     0,  // right
                         sy * sp, cp,    cy * sp, 0,  // up
                         sy * cp, -sp,   cy * cp, 0,  // forward
                         pos.x,   pos.y, pos.z,   1};
    for (int k = 0; k < 16; ++k) out[k] = m[k];
}

// Where a viewer's head (position in table metres, heading relative to the
// table, pitch) puts the game camera.
inline void TableCamera(float* out, Vec3 anchor, float tableYaw, float scale, Vec3 headM, float headYaw, float headPitch) {
    const Vec3 offsetUnits = Mul(RotateYaw(headM, tableYaw), 1.0f / scale);
    CameraWorld(out, tableYaw + headYaw, headPitch, Add(anchor, offsetUnits));
}

// Move the table anchor toward the followed character.
//   speed 0 = never follow, 1 = fastest (rate 10/s); the anchor only moves
//   once the character is more than `deadzone` units away from it, and jumps
//   straight there (no glide) when it is more than `snap` units away or not
//   yet set. Returns true when it jumped.
inline bool Follow(Vec3& anchor, bool& valid, Vec3 target, float dt, float speed, float deadzone, float snap) {
    const Vec3 d = Sub(target, anchor);
    const float len = Len(d);
    if (!valid || len > snap) {
        anchor = target;
        valid = true;
        return true;
    }
    if (speed <= 0.0f || len <= deadzone) return false;
    const Vec3 goal = Sub(target, Mul(d, deadzone / len));
    const float k = 1.0f - std::exp(-10.0f * speed * dt);
    anchor = Add(anchor, Mul(Sub(goal, anchor), k));
    return false;
}

// Turn the movement stick so "push forward" means away from the viewer on the
// table rather than away from the (hidden) game camera. The game reads the
// stick relative to its own camera heading `gameYaw`.
inline void RotateStick(float sx, float sy, float tableYaw, float gameYaw, float& ox, float& oy) {
    const float a = tableYaw - gameYaw, c = std::cos(a), s = std::sin(a);
    ox = sx * c + sy * s;
    oy = -sx * s + sy * c;
}

}  // namespace lhpvr::table
