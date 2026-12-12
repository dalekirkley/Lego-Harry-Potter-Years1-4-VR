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

// General 4x4 inverse (cofactors). Returns false for a singular matrix.
inline bool Invert4(float* out, const float* m) {
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (det > -1e-12f && det < 1e-12f) return false;
    det = 1.0f / det;
    for (int k = 0; k < 16; ++k) out[k] = inv[k] * det;
    return true;
}

// The clip-space plane (for IDirect3DDevice9::SetClipPlane with shaders)
// equal to the world plane `pw` (a,b,c,d: kept where a*x+b*y+c*z+d >= 0)
// under viewProj `vp` (row vectors: clip = world * vp): pc = inverse(vp) * pw.
inline bool ClipPlaneFromWorld(const float* vp, const float* pw, float* pc) {
    float inv[16];
    if (!Invert4(inv, vp)) return false;
    for (int r = 0; r < 4; ++r) pc[r] = inv[r * 4 + 0] * pw[0] + inv[r * 4 + 1] * pw[1] + inv[r * 4 + 2] * pw[2] + inv[r * 4 + 3] * pw[3];
    return true;
}

// True for the game's "local" cameras used by HUD 3D elements (portraits,
// hearts): an unrotated camera world matrix sitting within 2 units of the
// origin. Seen in every state (title, menus, loading, cutscene, gameplay);
// every other BuildView call in a frame uses the main scene camera.
inline bool IsLocalCamera(const float* w) {
    static const float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    for (int k = 0; k < 12; ++k) {
        const float d = w[k] - kIdentity[k];
        if (d > 1e-4f || d < -1e-4f) return false;
    }
    return w[12] * w[12] + w[13] * w[13] + w[14] * w[14] < 4.0f;
}

}  // namespace lhpvr
