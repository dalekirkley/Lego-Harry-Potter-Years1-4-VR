#pragma once
// Small matrix helpers for the game's view matrices.
// Convention (confirmed from game memory): Direct3D row-vector, row-major
// 4x4 floats: p_view = p_world * V; rows 0-2 = camera axes in view space,
// row 3 = translation.

namespace lhpvr {

// Move the camera by `units` along world +Y without changing where it looks:
// V' = T(0,-units,0) * V  ->  row3 -= units * row1.
inline void RaiseView(float* v, float units) {
    v[12] -= units * v[4];
    v[13] -= units * v[5];
    v[14] -= units * v[6];
}

// out = a * b (4x4 row-major)
inline void MatMul(float* out, const float* a, const float* b) {
    float r[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            r[i * 4 + j] = a[i * 4 + 0] * b[0 * 4 + j] + a[i * 4 + 1] * b[1 * 4 + j] + a[i * 4 + 2] * b[2 * 4 + j] +
                           a[i * 4 + 3] * b[3 * 4 + j];
    for (int k = 0; k < 16; ++k) out[k] = r[k];
}

// Inverse of a rigid transform (rotation rows 0-2 orthonormal + translation row 3).
inline void InvertRigid(float* out, const float* m) {
    float r[16] = {m[0], m[4], m[8], 0, m[1], m[5], m[9], 0, m[2], m[6], m[10], 0, 0, 0, 0, 1};
    for (int j = 0; j < 3; ++j) r[12 + j] = -(m[12] * r[0 + j] + m[13] * r[4 + j] + m[14] * r[8 + j]);
    for (int k = 0; k < 16; ++k) out[k] = r[k];
}

}  // namespace lhpvr
