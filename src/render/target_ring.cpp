#include "render/target_ring.h"

#include <windows.h>

#include <MinHook.h>

#include <cmath>
#include <cstdio>
#include <cstring>

#include "core/config.h"
#include "diagnostics/log.h"
#include "render/camera_hook.h"
#include "render/tabletop.h"

namespace lhpvr::target_ring {
namespace {

constexpr int kClear = 43, kDrawIndexedPrimitive = 82;  // IDirect3DDevice9 vtable slots
constexpr UINT kViewProjReg = 0;  // scene view-projection = c0..c3 (rows)
constexpr UINT kViewReg = 5;      // vs_view = c5..c7 (rows: view = R * p + T)
constexpr UINT kWorldReg = 39;    // world = c39..c42 (rows; translation in .w)
constexpr UINT kRingTriangles = 2;
// Where the game puts its target rings (measured 2026-12-14/15): flat squares in the
// HUD layer 0.92..0.99 in front of the camera, size 0.05..0.16 (a big ring 0.160 and a
// small one that shrinks 0.15 -> 0.054 as it locks on). The HUD plane is at 1.01..1.07;
// the level-start progress panel's squares sit at 0.932..0.949 with sizes 0.021, 0.085
// and 0.206 - so distance and size alone cannot tell them apart. What can: the rings
// spin (about 1.25 degrees per game frame); the panel's squares do not.
constexpr float kNear = 0.85f, kFar = 1.005f;
constexpr float kMinScale = 0.03f, kMaxScale = 0.19f;
constexpr float kMinStep = 0.5f, kMaxStep = 4.0f;  // spin change between frames that counts as spinning (deg)
constexpr int kSpinFrames = 6;                     // ... for this many frames in a row, the same way round
constexpr float kSameDirCos = 0.990f;              // same place on screen: within ~8 degrees
constexpr float kMaxTan = 0.0524f;                 // fallback object match: within 3 degrees of the line
constexpr int kMaxObjects = 4096;
constexpr int kTracks = 4;
constexpr double kStaleMs = 1000;  // a ring unseen this long is gone (a hitch or a snapshot can stall ~200 ms)
constexpr int kCands = 48;
constexpr int kCoarse = 24, kFine = 16, kProbes = kCoarse + kFine;

using Clear_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, DWORD, const D3DRECT*, DWORD, D3DCOLOR, float, DWORD);
using DIP_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
Clear_t g_realClear = nullptr;
DIP_t g_realDIP = nullptr;

bool g_hudLayer = false;  // after this frame's depth-only clear
bool g_stereo = false;    // this frame is a headset eye (and the flag is on)
bool g_flagRead = false;
float g_view[12] = {};    // latest vs_view rows
float g_prevView[12] = {};  // the view the previous frame ended with (the other eye's, in VR)
bool g_prevViewOk = false, g_viewThisFrame = false;
bool g_haveView = false;
float g_vp[16];           // this frame's scene view-projection (rows)
bool g_haveVP = false;
float g_hudVP[16];        // c0..c3 as uploaded in the HUD layer (diagnostics)
float g_obj[kMaxObjects][3];
int g_objects = 0;
unsigned g_frame = 0;

// The latest HUD-layer world matrix that could be a ring (checked at the draw).
bool g_cand = false;
float g_orig[12];          // its rows, as the game made them
float g_hudWorld[12] = {};  // the latest HUD-layer world matrix (diagnostics: NoteHudDraw)
int g_hudLines = 0;
float g_fixed[12];         // corrected rows, for this draw only
bool g_applied = false;
bool g_inside = false;     // our own uploads: not looked at

// Squares seen this frame and last frame (the other eye), to spot spinning ones.
struct Cand {
    float spin, scale, dir[3];
};
Cand g_prev[kCands], g_cur[kCands];
int g_prevN = 0, g_curN = 0;

// Depth probes: just before the game clears depth for its HUD layer, small invisible
// squares are drawn at points along a ring's line of sight, each counted by an
// occlusion query. The first one hidden by the scene marks the visible surface under
// the ring's centre (scenery included). Read back the next time the same eye is drawn.
struct ProbeSet {
    IDirect3DQuery9* q[kProbes] = {};
    float dist[kProbes] = {};
    bool issued[kProbes] = {};
};

struct EyeRing {
    float ring[3];  // direction of this eye's line of sight to the target
    float org[3];   // and where it starts (the camera that found the spot)
    double ms = -1e9;
};

// One ring followed over frames (the big and the small ring are two tracks).
struct Track {
    bool used = false;
    float spin = 0, scale = 0, dir[3] = {};
    double ms = -1e9;              // last drawn
    unsigned frame = 0;            // frame it was last matched in
    int still = 0;                 // frames in a row without turning
    int spins = 0;                 // frames in a row it turned by a ring's step, the same way round
    float lastStep = 0;            // signed turn last frame
    EyeRing eye[2];
    float vote = 0;                // > 0: found with the previous frame's camera (the blue ring), < 0: with
                                   // this frame's (the small ring) - from where the two eyes' lines meet
    float lastW[3] = {};           // the ring's direction from the game camera at the last draw
    int sameW = 0;                 // draws in a row it did not move (the game did not update its spot)
    float lineC[3] = {}, lineDir[3] = {}, d0 = 0;  // shared line of sight (last draw)
    double lineMs = -1e9;
    float dist = 0;                // smoothed distance along the line (0: none yet)
    float surface = 0;             // nearest probe result of the last 200 ms
    double surfaceMs = -1e9;
    // PLAYTEST-8g: at an object's edge the probes hit the object in one round and the
    // wall behind in the next (the eyes' lines differ a little) - the nearest hit of the
    // last 200 ms wins
    float recent[8] = {};
    double recentMs[8] = {-1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9, -1e9};
    int recentNext = 0;
    ProbeSet probe[2];
};
Track g_tracks[kTracks];
bool g_probesOff = false;

// Diagnostics
unsigned g_reused = 0;  // draws whose spot the game had not updated: the line it was found on reused
int g_burst = 0;        // frames of debug lines left after a snapshot
unsigned g_moved = 0, g_missed = 0, g_still = 0, g_probeRounds = 0, g_probeHits = 0;
DWORD g_lastLog = 0;
float g_lastFrom = 0, g_lastTo = 0;
int g_debugLines = 0;
bool g_debugOn = false;
bool DebugLine() { return g_debugOn && g_debugLines++ < 200; }

double NowMs() {
    static LARGE_INTEGER f{};
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    return static_cast<double>(c.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

void BeginFrameIfNeeded() {
    if (g_flagRead) return;
    g_flagRead = true;
    g_stereo = tabletop::FrameEye() >= 0 && live_config::Get()->GetBool("render.target_ring_depth");
}

HRESULT STDMETHODCALLTYPE HookClear(IDirect3DDevice9* d, DWORD n, const D3DRECT* r, DWORD flags, D3DCOLOR c, float z,
                                    DWORD st) {
    NoteClear(d, n, flags);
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

// The frame rings are recognised and followed in: the game's own camera (the game
// places its rings in front of it), so head turns and tilts do not change them
// (PLAYTEST-8f: past ~20 degrees of head turn the ring was no longer recognised).
// Rows like g_view: axes in the world, translation -axis.position. Falls back to
// this eye's view without a game camera.
float g_ref[12] = {};
void UpdateRef() {
    float gc[16];
    if (!camera_hook::MainCameraWorld(gc)) {
        memcpy(g_ref, g_view, sizeof(g_ref));
        return;
    }
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) g_ref[r * 4 + c] = gc[r * 4 + c];
        g_ref[r * 4 + 3] = -(gc[r * 4] * gc[12] + gc[r * 4 + 1] * gc[13] + gc[r * 4 + 2] * gc[14]);
    }
}

void ToView(const float* w, float v[3]) {
    for (int r = 0; r < 3; ++r) v[r] = g_ref[r * 4] * w[3] + g_ref[r * 4 + 1] * w[7] + g_ref[r * 4 + 2] * w[11] + g_ref[r * 4 + 3];
}

float Scale(const float* w) { return std::sqrt(w[0] * w[0] + w[4] * w[4] + w[8] * w[8]); }

// In-plane turn of a camera-facing square (degrees): its x axis seen from the camera.
float Spin(const float* w) {
    const float ax = g_ref[0] * w[0] + g_ref[1] * w[4] + g_ref[2] * w[8];
    const float ay = g_ref[4] * w[0] + g_ref[5] * w[4] + g_ref[6] * w[8];
    return std::atan2(ay, ax) * 57.29578f;
}

float SignedStep(float a, float b) {
    float d = std::fmod(a - b, 360.0f);
    if (d > 180) d -= 360;
    if (d <= -180) d += 360;
    return d;
}

float AngleStep(float a, float b) {
    float d = std::fmod(a - b, 360.0f);
    if (d > 180) d -= 360;
    if (d <= -180) d += 360;
    return std::fabs(d);
}

bool Similar(const Cand& a, float spin, float scale, const float dir[3], float maxStep) {
    const float r = scale / a.scale;
    if (r < 0.7f || r > 1.43f) return false;
    if (a.dir[0] * dir[0] + a.dir[1] * dir[1] + a.dir[2] * dir[2] < kSameDirCos) return false;
    return AngleStep(spin, a.spin) <= maxStep;
}

// Find (or start) the track for a square drawn now: true when it is a ring (has spun
// steadily for kSpinFrames frames).
Track* MatchTrack(float spin, float scale, const float dir[3], double now, bool spinning) {
    Track* best = nullptr;
    float bestStep = 1e9f;
    for (Track& t : g_tracks) {
        if (!t.used || now - t.ms > kStaleMs || t.frame == g_frame) continue;  // one draw per track per frame
        const Cand c{t.spin, t.scale, {t.dir[0], t.dir[1], t.dir[2]}};
        if (!Similar(c, spin, scale, dir, kMaxStep)) continue;
        const float st = AngleStep(spin, t.spin);
        if (st < bestStep) bestStep = st, best = &t;
    }
    if (best) {
        const float step = SignedStep(spin, best->spin);
        const bool turned = std::fabs(step) >= kMinStep && std::fabs(step) <= kMaxStep &&
                            (best->lastStep == 0 || (step > 0) == (best->lastStep > 0));
        // A ring turns every frame; a square that stops turning for 3 frames (e.g. a still
        // piece of the spell-charge meter that matched a ring passing through the same
        // angle) is no longer taken for a ring.
        best->still = turned ? 0 : best->still + 1;
        best->spins = turned ? best->spins + 1 : (best->spins >= kSpinFrames && best->still < 3 ? best->spins : 0);
        best->lastStep = step;
    }
    if (!best && spinning) {  // a new candidate ring: the oldest slot
        // A free or stale slot, else the oldest that is not a ring; never a ring still on screen.
        for (Track& t : g_tracks) {
            const bool live = t.used && now - t.ms < kStaleMs;
            if (live && t.spins >= kSpinFrames) continue;
            if (!best || (!live && best->used && now - best->ms < kStaleMs) || (live == (best->used && now - best->ms < kStaleMs) && t.ms < best->ms))
                best = &t;
        }
        if (!best) return nullptr;
        best->used = true;
        best->spins = 1;
        best->still = 0;
        best->lastStep = 0;
        best->dist = 0;
        best->vote = 0;
        best->surfaceMs = -1e9;
        for (double& m : best->recentMs) m = -1e9;
        best->lineMs = -1e9;
        best->eye[0].ms = best->eye[1].ms = -1e9;
        for (ProbeSet& p : best->probe)
            for (bool& b : p.issued) b = false;
    }
    if (best) {
        best->spin = spin, best->scale = scale, best->ms = now, best->frame = g_frame;
        memcpy(best->dir, dir, sizeof(best->dir));
    }
    return best;
}

// Ring `tr` is being drawn (eye `eye`, game matrix g_orig): fill g_fixed with it moved
// to its target. False: leave it as the game drew it.
// A line of sight from a view (rows: axes in the world, translation in [3]) through
// the screen direction de (view space, z = 1).
void LineFrom(const float* V, const float de[3], float c[3], float d[3]) {
    for (int j = 0; j < 3; ++j) {
        c[j] = -(V[0 * 4 + j] * V[0 * 4 + 3] + V[1 * 4 + j] * V[1 * 4 + 3] + V[2 * 4 + j] * V[2 * 4 + 3]);
        d[j] = V[0 * 4 + j] * de[0] + V[1 * 4 + j] * de[1] + V[2 * 4 + j] * de[2];
    }
    const float n = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (n > 1e-6f)
        for (int j = 0; j < 3; ++j) d[j] /= n;
}

// Where this eye's previous-frame line meets the other eye's (consecutive frames see
// the same target): in front = the previous-frame camera found the spot, behind (at
// about minus the distance) = this frame's camera did. Votes slowly (~10 frames).
void Vote(Track& tr, int eye, const float c[3], const float d[3], double now) {
    EyeRing& me = tr.eye[eye];
    const EyeRing& ot = tr.eye[eye ^ 1];
    if (now - ot.ms < 40.0) {
        const float b = d[0] * ot.ring[0] + d[1] * ot.ring[1] + d[2] * ot.ring[2];
        const float w0[3] = {c[0] - ot.org[0], c[1] - ot.org[1], c[2] - ot.org[2]};
        const float sep = std::sqrt(w0[0] * w0[0] + w0[1] * w0[1] + w0[2] * w0[2]);
        const float dd = d[0] * w0[0] + d[1] * w0[1] + d[2] * w0[2];
        const float ee = ot.ring[0] * w0[0] + ot.ring[1] * w0[1] + ot.ring[2] * w0[2];
        const float den = 1.0f - b * b;
        if (den > 1e-8f && sep > 1e-3f) {
            const float meet = (b * ee - dd) / den;
            if (std::fabs(meet) > 0.3f) tr.vote = std::fmax(-1.0f, std::fmin(1.0f, tr.vote + (meet > 0 ? 0.1f : -0.1f)));
            if (DebugLine())
                LOG_I("target_ring debug: ring %d eye %d previous-frame lines meet at %.3f -> %s frame's camera (vote %.1f)",
                      static_cast<int>(&tr - g_tracks), eye, meet, tr.vote < 0 ? "this" : "the previous", tr.vote);
        }
    }
    memcpy(me.ring, d, sizeof(me.ring));
    memcpy(me.org, c, sizeof(me.org));
}

bool Place(Track& tr, int eye, double now) {
    const float t[3] = {g_orig[3], g_orig[7], g_orig[11]};
    // The game places its markers from its own camera: at the target's spot on its flat
    // screen, ~1 unit in front of that camera (measured 2026-12-15 with the pretend head
    // turned and moved: the ring's direction from the game camera stayed put, both eyes
    // alike). So the target lies on the line from the game camera through the ring, and
    // the head plays no part (in the table view the head is far from the game camera).
    float gcam[16];
    if (!camera_hook::MainCameraWorld(gcam)) return false;
    const float gc[3] = {gcam[12], gcam[13], gcam[14]};
    const float rel[3] = {t[0] - gc[0], t[1] - gc[1], t[2] - gc[2]};
    const float d0 = std::sqrt(rel[0] * rel[0] + rel[1] * rel[1] + rel[2] * rel[2]);
    if (d0 < 1e-3f) return false;
    // How the game got there (fitted 2026-12-15: 700 ring draws at 9 head poses all point
    // at one spot within 0.3 degrees): it finds the target's spot on screen with the
    // camera of the PREVIOUS frame (in the headset: the other eye, with the headset's
    // lens), then draws the ring at that spot in front of its own camera through its own,
    // narrower lens. Undo that: ring -> screen spot (game lens) -> direction from the
    // previous frame's eye (headset lens). Without a headset lens both lenses are the
    // game's and the line is simply game camera -> ring.
    float mc[3], dir[3];
    float gfov = 0, ghw = 0, efov = 0, ehw = 0;
    const float w[3] = {gcam[0] * rel[0] + gcam[1] * rel[1] + gcam[2] * rel[2],
                        gcam[4] * rel[0] + gcam[5] * rel[1] + gcam[6] * rel[2],
                        gcam[8] * rel[0] + gcam[9] * rel[1] + gcam[10] * rel[2]};
    // PLAYTEST-8g (green ring on a barrel right in one eye, off in the other): some
    // markers get a new spot only every second or third frame. Then this frame's
    // "previous frame" is not the camera that found the spot - keep the line worked out
    // when the spot last changed (up to 4 frames).
    const float wl = std::sqrt(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]);
    const float wn[3] = {w[0] / wl, w[1] / wl, w[2] / wl};
    const bool same = now - tr.lineMs < 50.0 && tr.sameW < 4 && std::fabs(wn[0] - tr.lastW[0]) < 2e-5f &&
                      std::fabs(wn[1] - tr.lastW[1]) < 2e-5f && std::fabs(wn[2] - tr.lastW[2]) < 2e-5f;
    if (same) {
        ++tr.sameW;
        ++g_reused;
        memcpy(mc, tr.lineC, sizeof(mc));
        memcpy(dir, tr.lineDir, sizeof(dir));
    } else if (w[2] > 0.05f && g_prevViewOk && camera_hook::GameLens(gfov, ghw) && camera_hook::UsedLens(efov, ehw) &&
               gfov > 0.05f && ghw > 0.05f && efov > 0.05f && ehw > 0.05f) {
        const float gty = std::tan(0.5f * gfov), etY = std::tan(0.5f * efov);
        const float de[3] = {w[0] / w[2] * (etY / ehw) / (gty / ghw), w[1] / w[2] * etY / gty, 1.0f};
        // PLAYTEST-8h: the big ring's spot comes from the previous frame's camera, the
        // small (selected-object) ring's from this frame's - the two eyes' lines meet
        // behind the camera when the wrong one is assumed. Both lines are worked out;
        // the previous-frame one decides (via tr.vote) which is used.
        float pc[3], pd[3], cc[3], cd[3];
        LineFrom(g_prevView, de, pc, pd);
        LineFrom(g_view, de, cc, cd);
        Vote(tr, eye, pc, pd, now);
        const bool cur = tr.vote < 0;
        memcpy(mc, cur ? cc : pc, sizeof(mc));
        memcpy(dir, cur ? cd : pd, sizeof(dir));
    } else {
        memcpy(mc, gc, sizeof(mc));
        memcpy(dir, rel, sizeof(dir));
    }
    if (!same) {
        tr.sameW = 0;
        memcpy(tr.lastW, wn, sizeof(wn));
    }
    const float dn = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    if (dn < 1e-4f) return false;
    for (float& v : dir) v /= dn;
    EyeRing& me = tr.eye[eye];
    me.ms = now;

    memcpy(tr.lineC, mc, sizeof(mc));
    memcpy(tr.lineDir, dir, sizeof(dir));
    tr.d0 = d0, tr.lineMs = now;
    float target = 0;
    const char* how = "nothing, holding";
    if (now - tr.surfaceMs < kStaleMs && tr.surface > d0 * 1.02f) {
        target = tr.surface, how = "surface at";
    } else {  // fallback: a world object on the line
        float bestTan = kMaxTan;
        for (int i = 0; i < g_objects; ++i) {
            const float v[3] = {g_obj[i][0] - mc[0], g_obj[i][1] - mc[1], g_obj[i][2] - mc[2]};
            const float along = v[0] * dir[0] + v[1] * dir[1] + v[2] * dir[2];
            if (along < d0 * 1.3f || along > 500.0f) continue;
            const float len2 = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
            const float tn = std::sqrt(std::fmax(0.0f, len2 - along * along)) / along;
            if (tn < bestTan) bestTan = tn, target = along, how = "object at";
        }
    }
    if (target > 0) tr.dist = tr.dist > 0 ? tr.dist + (target - tr.dist) * 0.25f : target;  // glide, ~30 ms
    if (DebugLine())
        LOG_I("target_ring debug: ring %d eye %d scale %.3f, %.3f from the game camera %.3f %.3f %.3f%s; %s %.3f, using %.3f "
              "-> at %.3f %.3f %.3f",
              static_cast<int>(&tr - g_tracks), eye, Scale(g_orig), d0, gc[0], gc[1], gc[2],
              same ? " (spot not updated: line kept)" : "", how, target, tr.dist,
              mc[0] + dir[0] * tr.dist, mc[1] + dir[1] * tr.dist, mc[2] + dir[2] * tr.dist);
    if (tr.dist <= 0) return false;  // nothing found since the ring appeared
    // On the line at the target, the size it has for the game camera there, turned from
    // facing the game camera to facing this eye (the same turn for both eyes).
    float q[3];
    for (int i = 0; i < 3; ++i) q[i] = mc[i] + dir[i] * tr.dist;
    // same angle the ring covers for the game camera, at the target's distance from this eye
    float cam[3];
    CameraPos(cam);
    const float k = std::sqrt((q[0] - cam[0]) * (q[0] - cam[0]) + (q[1] - cam[1]) * (q[1] - cam[1]) +
                              (q[2] - cam[2]) * (q[2] - cam[2])) / d0;
    float turn[3][3];  // eye axes (world) times game-camera axes: Reye^T * Rgame
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b)
            turn[a][b] = g_view[0 * 4 + a] * gcam[0 * 4 + b] + g_view[1 * 4 + a] * gcam[1 * 4 + b] +
                         g_view[2 * 4 + a] * gcam[2 * 4 + b];
    const bool face = live_config::Get()->GetBool("render.target_ring_face_eye");
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            const float m = face ? turn[r][0] * g_orig[0 * 4 + c] + turn[r][1] * g_orig[1 * 4 + c] + turn[r][2] * g_orig[2 * 4 + c]
                                 : g_orig[r * 4 + c];
            g_fixed[r * 4 + c] = m * k;
        }
        g_fixed[r * 4 + 3] = q[r];
    }
    g_lastFrom = d0, g_lastTo = tr.dist;
    return true;
}

// Read a track's last probes for this eye: the distance of the first hidden one.
void ReadProbes(Track& tr, ProbeSet& ps) {
    DWORD count[kProbes] = {};
    DWORD most = 0;
    bool any = false;
    for (int i = 0; i < kProbes; ++i) {
        if (!ps.issued[i]) continue;
        if (ps.q[i]->GetData(&count[i], sizeof(DWORD), 0) != S_OK) {  // not ready: drop this round
            for (bool& b : ps.issued) b = false;
            return;
        }
        any = true;
        if (count[i] > most) most = count[i];
    }
    if (!any || most == 0) {
        for (bool& b : ps.issued) b = false;
        return;
    }
    float hidden = 1e9f, visibleBelow = 0;
    for (int i = 0; i < kProbes; ++i)
        if (ps.issued[i] && count[i] * 2 <= most && ps.dist[i] < hidden) hidden = ps.dist[i];
    for (int i = 0; i < kProbes; ++i)
        if (ps.issued[i] && count[i] * 2 > most && ps.dist[i] < hidden && ps.dist[i] > visibleBelow)
            visibleBelow = ps.dist[i];
    ++g_probeRounds;
    if (DebugLine()) {
        char line[1024];
        int n = 0;
        for (int i = 0; i < kProbes && n < 900; ++i)
            if (ps.issued[i]) n += sprintf_s(line + n, sizeof(line) - n, " %.2f:%lu", ps.dist[i], count[i]);
        LOG_I("target_ring debug: ring %d probes (distance:pixels)%s", static_cast<int>(&tr - g_tracks), line);
    }
    if (hidden < 1e9f) {
        const double now = NowMs();
        tr.recent[tr.recentNext] = visibleBelow > 0 ? (hidden + visibleBelow) * 0.5f : hidden;
        tr.recentMs[tr.recentNext] = now;
        tr.recentNext = (tr.recentNext + 1) % 8;
        float nearest = 1e9f;
        for (int i = 0; i < 8; ++i)
            if (now - tr.recentMs[i] < 200.0) nearest = std::fmin(nearest, tr.recent[i]);
        tr.surface = nearest;
        tr.surfaceMs = now;
        ++g_probeHits;
    }
    for (bool& b : ps.issued) b = false;
}

void IssueProbes(IDirect3DDevice9* d, int eye) {
    const double now = NowMs();
    bool want = false;
    for (Track& tr : g_tracks) {
        if (!tr.used) continue;
        ProbeSet& ps = tr.probe[eye];
        if (!ps.q[0]) {
            for (auto& q : ps.q)
                if (FAILED(d->CreateQuery(D3DQUERYTYPE_OCCLUSION, &q))) {
                    LOG_E("target_ring: occlusion queries not available; depth probes off");
                    g_probesOff = true;
                    return;
                }
        }
        ReadProbes(tr, ps);
        if (now - tr.lineMs < kStaleMs && tr.d0 > 0) want = true;
    }
    if (!want || !g_haveVP) return;
    IDirect3DSurface9* ds = nullptr;
    if (FAILED(d->GetDepthStencilSurface(&ds)) || !ds) return;
    ds->Release();
    D3DVIEWPORT9 vp;
    d->GetViewport(&vp);
    // Save what we change; set it back through the device (other modules mirror some of it).
    static const D3DRENDERSTATETYPE rs[] = {D3DRS_ZENABLE, D3DRS_ZFUNC, D3DRS_ZWRITEENABLE, D3DRS_COLORWRITEENABLE,
                                            D3DRS_STENCILENABLE, D3DRS_ALPHATESTENABLE, D3DRS_ALPHABLENDENABLE,
                                            D3DRS_CULLMODE, D3DRS_SCISSORTESTENABLE, D3DRS_FOGENABLE,
                                            D3DRS_CLIPPLANEENABLE};
    constexpr int kRS = sizeof(rs) / sizeof(rs[0]);
    DWORD old[kRS];
    for (int i = 0; i < kRS; ++i) d->GetRenderState(rs[i], &old[i]);
    IDirect3DVertexShader9* vs = nullptr;
    IDirect3DPixelShader9* psh = nullptr;
    IDirect3DVertexDeclaration9* decl = nullptr;
    IDirect3DVertexBuffer9* vb = nullptr;
    UINT vbOff = 0, vbStride = 0;
    d->GetVertexShader(&vs);
    d->GetPixelShader(&psh);
    d->GetVertexDeclaration(&decl);
    d->GetStreamSource(0, &vb, &vbOff, &vbStride);
    static const DWORD set[kRS] = {D3DZB_TRUE, D3DCMP_LESSEQUAL, FALSE, 0, FALSE, FALSE, FALSE, D3DCULL_NONE, FALSE,
                                   FALSE, 0};
    g_inside = true;
    for (int i = 0; i < kRS; ++i) d->SetRenderState(rs[i], set[i]);
    d->SetVertexShader(nullptr);
    d->SetPixelShader(nullptr);
    d->SetFVF(D3DFVF_XYZRHW);
    for (Track& tr : g_tracks) {
        if (!tr.used || now - tr.lineMs >= kStaleMs || tr.d0 <= 0) continue;
        ProbeSet& ps = tr.probe[eye];
        // Distances: coarse steps from just past the ring to far away, fine steps around the last surface.
        float dist[kProbes];
        const float nearD = tr.d0 * 1.05f, farD = 80.0f;
        for (int i = 0; i < kCoarse; ++i) dist[i] = nearD * std::pow(farD / nearD, i / float(kCoarse - 1));
        const float c = tr.surface > nearD && now - tr.surfaceMs < 300 ? tr.surface : 0;
        for (int i = 0; i < kFine; ++i) dist[kCoarse + i] = c > 0 ? c * (0.85f + 0.3f * i / float(kFine - 1)) : 0;
        for (int i = 0; i < kProbes; ++i) {
            ps.issued[i] = false;
            if (dist[i] <= 0) continue;
            float p[3];
            for (int k = 0; k < 3; ++k) p[k] = tr.lineC[k] + tr.lineDir[k] * dist[i];
            float clip[4];
            for (int r = 0; r < 4; ++r)
                clip[r] = g_vp[r * 4] * p[0] + g_vp[r * 4 + 1] * p[1] + g_vp[r * 4 + 2] * p[2] + g_vp[r * 4 + 3];
            if (clip[3] <= 1e-4f) continue;
            const float nx = clip[0] / clip[3], ny = clip[1] / clip[3], nz = clip[2] / clip[3];
            if (nx < -1 || nx > 1 || ny < -1 || ny > 1 || nz < 0 || nz > 1) continue;
            const float sx = vp.X + (nx + 1) * 0.5f * vp.Width, sy = vp.Y + (1 - ny) * 0.5f * vp.Height;
            const float z = vp.MinZ + nz * (vp.MaxZ - vp.MinZ), rhw = 1.0f / clip[3];
            const float h = 2.0f;
            const float quad[4][4] = {{sx - h, sy - h, z, rhw}, {sx + h, sy - h, z, rhw}, {sx - h, sy + h, z, rhw},
                                      {sx + h, sy + h, z, rhw}};
            ps.q[i]->Issue(D3DISSUE_BEGIN);
            d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(quad[0]));
            ps.q[i]->Issue(D3DISSUE_END);
            ps.dist[i] = dist[i];
            ps.issued[i] = true;
        }
    }
    for (int i = 0; i < kRS; ++i) d->SetRenderState(rs[i], old[i]);
    d->SetVertexDeclaration(decl);
    d->SetVertexShader(vs);
    d->SetPixelShader(psh);
    d->SetStreamSource(0, vb, vbOff, vbStride);
    g_inside = false;
    if (vs) vs->Release();
    if (psh) psh->Release();
    if (decl) decl->Release();
    if (vb) vb->Release();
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

void NoteClear(IDirect3DDevice9* d, DWORD rects, DWORD flags) {
    if (rects != 0 || flags != (D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL) || g_hudLayer) return;
    BeginFrameIfNeeded();
    const int eye = tabletop::FrameEye();
    if (g_stereo && eye >= 0 && eye <= 1 && !g_probesOff) IssueProbes(d, eye);  // the scene's depth, before it goes
    g_hudLayer = true;
}

const float* OnUpload(UINT start, const float* data, UINT count) {
    if (!data || g_inside || start >= 256) return data;
    BeginFrameIfNeeded();
    if (!g_stereo) return data;
    if (start <= kViewReg && start + count >= kViewReg + 3) {
        memcpy(g_view, data + (kViewReg - start) * 4, sizeof(g_view));
        g_viewThisFrame = true;
        g_haveView = true;
    }
    if (!g_hudLayer && start <= kViewProjReg && start + count >= kViewProjReg + 4) {
        const float* m = data + (kViewProjReg - start) * 4;
        // A perspective matrix (w from depth), not the flat ones of the glow passes.
        if (std::fabs(m[12]) + std::fabs(m[13]) + std::fabs(m[14]) > 0.5f) memcpy(g_vp, m, sizeof(g_vp)), g_haveVP = true;
    }
    if (g_hudLayer && start <= kViewProjReg && start + count >= kViewProjReg + 4)
        memcpy(g_hudVP, data + (kViewProjReg - start) * 4, sizeof(g_hudVP));
    if (start > kWorldReg || start + count < kWorldReg + 3) return data;
    const float* w = data + (kWorldReg - start) * 4;
    if (g_hudLayer) memcpy(g_hudWorld, w, sizeof(g_hudWorld));
    g_cand = false;  // a new world matrix replaces the last one
    if (!g_hudLayer && g_debugOn && g_hudLines < 500) {
        // diagnostics (PLAYTEST-8g green ring): scene drawings placed ~1 unit in front of the game camera
        UpdateRef();
        float v[3];
        ToView(w, v);
        const float sc = Scale(w);
        if (v[2] > 0.7f && v[2] < 1.1f && sc > 0.005f && sc < 0.6f) {
            ++g_hudLines;
            LOG_I("target_ring debug: scene drawing near the game camera, eye %d: at %.3f %.3f %.3f scale %.3f spin %.1f",
                  tabletop::FrameEye(), v[0], v[1], v[2], sc, Spin(w));
        }
    }
    if (!g_hudLayer) {
        // 3D pass: remember where objects are (fallback when the depth probes find nothing).
        if (g_objects < kMaxObjects && (w[3] != 0.0f || w[7] != 0.0f || w[11] != 0.0f)) {
            float* o = g_obj[g_objects];
            if (g_objects == 0 || o[-3] != w[3] || o[-2] != w[7] || o[-1] != w[11]) {
                o[0] = w[3], o[1] = w[7], o[2] = w[11];
                ++g_objects;
            }
        }
    } else if (g_haveView) {
        float v[3];
        UpdateRef();
        ToView(w, v);
        const float s = Scale(w);
        if (v[2] > kNear && v[2] < kFar && s >= kMinScale && s <= kMaxScale) {
            memcpy(g_orig, w, sizeof(g_orig));
            g_cand = true;
        }
    }
    return data;
}

void BeforeIndexedDraw(IDirect3DDevice9* d, UINT primitives) {
    if (!g_hudLayer || !g_cand) return;
    if (primitives != kRingTriangles) {
        if (g_debugOn && DebugLine())
            LOG_I("target_ring debug: DrawIndexedPrimitive %u triangle(s) with a ring-like matrix", primitives);
        return;
    }
    const int eye = tabletop::FrameEye();
    if (eye < 0 || eye > 1) return;
    float v[3];
    ToView(g_orig, v);
    const float len = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    const float dir[3] = {v[0] / len, v[1] / len, v[2] / len};
    const float spin = Spin(g_orig), scale = Scale(g_orig);
    bool spinning = false;
    for (int i = 0; i < g_prevN && !spinning; ++i)
        spinning = Similar(g_prev[i], spin, scale, dir, kMaxStep) && AngleStep(spin, g_prev[i].spin) >= kMinStep;
    if (g_curN < kCands) g_cur[g_curN++] = Cand{spin, scale, {dir[0], dir[1], dir[2]}};
    const double now = NowMs();
    Track* tr = MatchTrack(spin, scale, dir, now, spinning);
    const bool ring = tr && tr->spins >= kSpinFrames;
    if (tr && DebugLine())
        LOG_I("target_ring debug: square eye %d view %.3f %.3f %.3f scale %.3f spin %.1f%s -> %s", eye, v[0], v[1], v[2],
              scale, spin, spinning ? " (turned)" : "", ring ? "ring" : tr ? "watching" : "not a ring");
    if (!ring) {
        ++g_still;
        return;
    }
    if (!Place(*tr, eye, now)) {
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
    const bool on = live_config::Get()->GetBool("dev.ring_log") || g_burst > 0;
    if (g_burst > 0) --g_burst;
    if (on && !g_debugOn) g_debugLines = 0, g_hudLines = 0;
    g_debugOn = on;
    g_prevViewOk = g_viewThisFrame;
    if (g_viewThisFrame) memcpy(g_prevView, g_view, sizeof(g_view));
    g_viewThisFrame = false;
    g_hudLayer = false;
    g_flagRead = false;
    g_objects = 0;
    g_cand = g_applied = false;
    g_haveVP = false;
    ++g_frame;
    memcpy(g_prev, g_cur, sizeof(Cand) * g_curN);
    g_prevN = g_curN;
    g_curN = 0;
    const DWORD now = GetTickCount();
    if ((g_moved || g_missed) && now - g_lastLog > 10000) {
        g_lastLog = now;
        LOG_I("target_ring: rings drawn at their target %u time(s) (last: %.2f -> %.2f), %u time(s) left as the game "
              "drew them (no depth yet), %u flat square(s) not spinning (left alone); depth probes found a surface "
              "%u of %u time(s); %u draw(s) with the spot not updated (line kept)",
              g_moved, g_lastFrom, g_lastTo, g_missed, g_still, g_probeHits, g_probeRounds, g_reused);
        g_moved = g_missed = g_still = g_reused = 0;
        g_probeHits = g_probeRounds = 0;
    }
}

void NoteHudDraw(const char* kind, unsigned prims, int route) {
    if (!g_debugOn || !g_hudLayer || g_hudLines >= 500) return;
    ++g_hudLines;
    UpdateRef();
    float v[3];
    ToView(g_hudWorld, v);
    LOG_I("target_ring debug: HUD draw eye %d %s %u prim(s) route %d world at %.3f %.3f %.3f scale %.3f spin %.1f",
          tabletop::FrameEye(), kind, prims, route, v[0], v[1], v[2], Scale(g_hudWorld), Spin(g_hudWorld));
}

bool DebugOn() { return g_debugOn && g_debugLines < 400; }

void DebugBurst() { g_burst = 12; }  // a snapshot: log the rings of the next 12 frames

}  // namespace lhpvr::target_ring
