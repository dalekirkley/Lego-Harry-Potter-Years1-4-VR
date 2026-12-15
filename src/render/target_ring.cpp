#include "render/target_ring.h"

#include <windows.h>

#include <MinHook.h>

#include <cmath>
#include <cstring>

#include "core/config.h"
#include "diagnostics/log.h"
#include "render/tabletop.h"

namespace lhpvr::target_ring {
namespace {

constexpr int kClear = 43, kDrawIndexedPrimitive = 82;  // IDirect3DDevice9 vtable slots
constexpr UINT kViewReg = 5;    // vs_view = c5..c7 (rows: view = R * p + T)
constexpr UINT kWorldReg = 39;  // world = c39..c42 (rows; translation in .w)
// How far in front of the camera (view z) the game puts the ring: 0.916..0.917 in
// every frame seen (2026-12-14). Other HUD-layer pieces: HUD 1.01..1.07; the
// level-start progress panel's counter digits and icons, also flat squares, at
// 0.932..0.940 (and its spinning 3D icons 0.93..0.97). Outside the window the
// ring is simply left as the game drew it.
constexpr float kMarkerNear = 0.905f, kMarkerFar = 0.926f;
constexpr float kMinScale = 0.05f;  // the ring is 0.16; tiny pieces are not markers
constexpr UINT kRingTriangles = 2;
constexpr float kMaxTan = 0.0524f;  // target object within 3 degrees of the ring's line of sight
constexpr int kMaxObjects = 4096;

using Clear_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
using DIP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
Clear_t g_realClear = nullptr;
DIP_t g_realDIP = nullptr;

bool g_hudLayer = false;  // after this frame's depth-only clear
bool g_stereo = false;    // this frame is a headset eye (and the flag is on)
bool g_flagRead = false;
float g_view[12] = {};    // latest vs_view rows
bool g_haveView = false;
float g_obj[kMaxObjects][3];
int g_objects = 0;

// The latest HUD-layer world matrix at the ring's distance (checked at the draw).
bool g_cand = false;       // a ring-like matrix is on the device
float g_orig[12];          // its rows, as the game made them
float g_fixed[12];         // corrected rows, for this draw only
bool g_applied = false;    // the corrected matrix is on the device for this draw
bool g_inside = false;     // our own uploads: not looked at

// Last ring per eye (AFR: the other eye was drawn one frame ago), for one shared line of sight.
struct EyeRing {
    float cam[3], ring[3];
    double ms = -1e9;
};
EyeRing g_eye[2];
float g_dist = 0;          // smoothed distance of the target along the shared line (0: none yet)
double g_lastSeen = -1e9;  // last ring draw (ms)

double NowMs() {
    static LARGE_INTEGER f{};
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

// Diagnostics: moved / no object found, logged now and then.
unsigned g_moved = 0, g_missed = 0;
DWORD g_lastLog = 0;
float g_lastFrom = 0, g_lastTo = 0, g_lastDeg = 0;

// dev.ring_log: up to 80 lines each time it is switched on.
bool DebugLine() {
    static int lines = 0;
    static bool wasOn = false;
    const bool on = live_config::Get()->GetBool("dev.ring_log");
    if (on && !wasOn) lines = 0;
    wasOn = on;
    return on && lines++ < 80;
}

void BeginFrameIfNeeded() {
    if (g_flagRead) return;
    g_flagRead = true;
    g_stereo = tabletop::FrameEye() >= 0 && live_config::Get()->GetBool("render.target_ring_depth");
}

HRESULT STDMETHODCALLTYPE HookClear(IDirect3DDevice9* d, DWORD n, const D3DRECT* r, DWORD flags, D3DCOLOR c, float z,
                                    DWORD st) {
    NoteClear(n, flags);
    return g_realClear(d, n, r, flags, c, z, st);
}

HRESULT STDMETHODCALLTYPE HookDIP(IDirect3DDevice9* d, D3DPRIMITIVETYPE t, INT b, UINT mi, UINT nv, UINT si, UINT c) {
    BeforeIndexedDraw(d, c);
    const HRESULT hr = g_realDIP(d, t, b, mi, nv, si, c);
    AfterIndexedDraw(d);
    return hr;
}

// Camera position from the view rows: C = -R^T T.
void CameraPos(float c[3]) {
    for (int j = 0; j < 3; ++j)
        c[j] = -(g_view[0 * 4 + j] * g_view[0 * 4 + 3] + g_view[1 * 4 + j] * g_view[1 * 4 + 3] +
                 g_view[2 * 4 + j] * g_view[2 * 4 + 3]);
}

// A HUD-layer world matrix (3 rows): at the ring's distance and size?
bool RingLike(const float* w) {
    const float vz = g_view[8] * w[3] + g_view[9] * w[7] + g_view[10] * w[11] + g_view[11];
    if (vz <= kMarkerNear || vz >= kMarkerFar) return false;
    return std::sqrt(w[0] * w[0] + w[4] * w[4] + w[8] * w[8]) >= kMinScale;
}

// The ring is being drawn (eye `eye`, game matrix g_orig): fill g_fixed with it
// moved to its target. False: leave it as the game drew it.
bool Place(int eye, double now) {
    float cam[3];
    CameraPos(cam);
    const float t[3] = {g_orig[3], g_orig[7], g_orig[11]};
    EyeRing& me = g_eye[eye];
    memcpy(me.cam, cam, sizeof(cam));
    memcpy(me.ring, t, sizeof(t));
    me.ms = now;
    if (now - g_lastSeen > 500) g_dist = 0;  // the ring just appeared: no held distance
    g_lastSeen = now;
    // One line of sight for both eyes: from between the eyes through between their rings
    // (the game's per-eye rings are not on lines to the target from each eye).
    float mc[3], mr[3];
    const EyeRing& other = g_eye[1 - eye];
    const bool paired = now - other.ms < 60;
    for (int i = 0; i < 3; ++i) {
        mc[i] = paired ? (cam[i] + other.cam[i]) * 0.5f : cam[i];
        mr[i] = paired ? (t[i] + other.ring[i]) * 0.5f : t[i];
    }
    float dir[3] = {mr[0] - mc[0], mr[1] - mc[1], mr[2] - mc[2]};
    const float d0 = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (d0 < 1e-4f) return false;
    for (float& v : dir) v /= d0;
    float bestTan = kMaxTan, bestAlong = 0;
    for (int i = 0; i < g_objects; ++i) {
        const float v[3] = {g_obj[i][0] - mc[0], g_obj[i][1] - mc[1], g_obj[i][2] - mc[2]};
        const float along = v[0] * dir[0] + v[1] * dir[1] + v[2] * dir[2];
        if (along < d0 * 1.3f || along > 500.0f) continue;
        const float len2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
        const float tn = std::sqrt(std::fmax(0.0f, len2 - along * along)) / along;
        if (tn < bestTan) bestTan = tn, bestAlong = along;
    }
    const bool found = bestAlong > 0;
    if (found) {
        g_dist = g_dist > 0 ? g_dist + (bestAlong - g_dist) * 0.25f : bestAlong;  // glide, ~30 ms
        g_lastDeg = std::atan(bestTan) * 57.29578f;
    }
    if (DebugLine())
        LOG_I("target_ring debug: eye %d paired %d ring %.3f from the cameras' middle, object %s %.3f, using %.3f",
              eye, paired ? 1 : 0, d0, found ? "at" : "none, holding", bestAlong, g_dist);
    if (g_dist <= 0) return false;  // nothing found since the ring appeared
    // Shared point on the line; this eye's ring enlarged so it covers the same angle.
    float q[3];
    for (int i = 0; i < 3; ++i) q[i] = mc[i] + dir[i] * g_dist;
    const float qx = q[0] - cam[0], qy = q[1] - cam[1], qz = q[2] - cam[2];
    const float tx = t[0] - cam[0], ty = t[1] - cam[1], tz = t[2] - cam[2];
    const float k = std::sqrt(qx * qx + qy * qy + qz * qz) / std::fmax(1e-4f, std::sqrt(tx * tx + ty * ty + tz * tz));
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) g_fixed[r * 4 + c] = g_orig[r * 4 + c] * k;
        g_fixed[r * 4 + 3] = q[r];
    }
    g_lastFrom = d0, g_lastTo = g_dist;
    return true;
}

}  // namespace

void Install(IDirect3DDevice9* dev, bool reconInstalled, bool drawHookedElsewhere) {
    void** vt = *reinterpret_cast<void***>(dev);
    if (!reconInstalled && !g_realClear) {  // recon owns Clear and forwards it
        MH_STATUS s = MH_CreateHook(vt[kClear], reinterpret_cast<void*>(&HookClear),
                                    reinterpret_cast<void**>(&g_realClear));
        if (s == MH_OK) s = MH_EnableHook(vt[kClear]);
        if (s != MH_OK) LOG_E("target_ring: Clear hook failed: %s", MH_StatusToString(s));
    }
    if (!drawHookedElsewhere && !g_realDIP) {  // else the HUD panel / recon call Before/AfterIndexedDraw
        MH_STATUS s = MH_CreateHook(vt[kDrawIndexedPrimitive], reinterpret_cast<void*>(&HookDIP),
                                    reinterpret_cast<void**>(&g_realDIP));
        if (s == MH_OK) s = MH_EnableHook(vt[kDrawIndexedPrimitive]);
        if (s != MH_OK) LOG_E("target_ring: DrawIndexedPrimitive hook failed: %s", MH_StatusToString(s));
    }
    LOG_I("target_ring: on (flag render.target_ring_depth); depth clear via %s, draws via %s",
          reconInstalled ? "recon" : "its own hook", drawHookedElsewhere ? "the HUD panel / recon" : "its own hook");
}

void NoteClear(DWORD rects, DWORD flags) {
    if (rects == 0 && flags == (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL)) g_hudLayer = true;
}

const float* OnUpload(UINT start, const float* data, UINT count) {
    if (!data || g_inside || start >= 256) return data;
    BeginFrameIfNeeded();
    if (!g_stereo) return data;
    if (start <= kViewReg && start + count >= kViewReg + 3) {
        memcpy(g_view, data + (kViewReg - start) * 4, sizeof(g_view));
        g_haveView = true;
    }
    if (start > kWorldReg || start + count < kWorldReg + 3) return data;
    const float* w = data + (kWorldReg - start) * 4;
    g_cand = false;  // a new world matrix replaces the last one
    if (!g_hudLayer) {
        // 3D pass: remember where objects are (static world geometry sits at the origin).
        if (g_objects < kMaxObjects && (w[3] != 0.0f || w[7] != 0.0f || w[11] != 0.0f)) {
            float* o = g_obj[g_objects];
            if (g_objects == 0 || o[-3] != w[3] || o[-2] != w[7] || o[-1] != w[11]) {
                o[0] = w[3], o[1] = w[7], o[2] = w[11];
                ++g_objects;
            }
        }
    } else if (g_haveView && RingLike(w)) {
        memcpy(g_orig, w, sizeof(g_orig));
        g_cand = true;
    }
    return data;
}

void BeforeIndexedDraw(IDirect3DDevice9* d, UINT primitives) {
    if (primitives != kRingTriangles || !g_hudLayer || !g_cand) return;
    const int eye = tabletop::FrameEye();
    if (eye < 0 || eye > 1) return;
    if (!Place(eye, NowMs())) {
        ++g_missed;
        return;
    }
    g_inside = true;
    d->SetVertexShaderConstantF(kWorldReg, g_fixed, 3);
    g_inside = false;
    g_applied = true;
    ++g_moved;
}

void AfterIndexedDraw(IDirect3DDevice9* d) {
    if (!g_applied) return;
    g_inside = true;
    d->SetVertexShaderConstantF(kWorldReg, g_orig, 3);  // the game's own value back
    g_inside = false;
    g_applied = false;
}

void OnPresent() {
    g_hudLayer = false;
    g_flagRead = false;
    g_objects = 0;
    g_cand = g_applied = false;
    const DWORD now = GetTickCount();
    if ((g_moved || g_missed) && now - g_lastLog > 10000) {
        g_lastLog = now;
        LOG_I("target_ring: ring drawn at its target %u time(s) (last: %.2f -> %.2f, last object %.1f deg off the line), "
              "%u time(s) left as the game drew it (no object since it appeared)",
              g_moved, g_lastFrom, g_lastTo, g_lastDeg, g_missed);
        g_moved = g_missed = 0;
    }
}

}  // namespace lhpvr::target_ring
