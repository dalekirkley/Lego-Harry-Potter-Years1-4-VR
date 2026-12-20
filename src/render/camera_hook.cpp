#include "render/camera_hook.h"

#include "core/view_align.h"

#include <windows.h>

#include <MinHook.h>

#include <atomic>
#include <intrin.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/entry.h"
#include "diagnostics/log.h"
#include "render/motion_blur.h"
#include "render/tabletop.h"
#include "render/view_math.h"

namespace lhpvr::camera_hook {
namespace {

// Game build 660. Address is fixed (no ASLR); the code bytes are checked
// before hooking so a different build or a failed decrypt can never be patched.
constexpr uintptr_t kBuildViewRva = 0x5368F0;  // 0x9368F0 - image base 0x400000
constexpr unsigned char kBuildViewSig[] = {0x83, 0xEC, 0x0C, 0x8B, 0x4C, 0x24, 0x14, 0xD9,
                                           0x41, 0x30, 0x8B, 0x44, 0x24, 0x10, 0xD9, 0xE0};

using BuildView_t = void(__cdecl*)(float* outView, const float* cameraWorld);
BuildView_t g_real = nullptr;
bool g_installed = false;

std::atomic<unsigned> g_calls{0}, g_callsLast{0};
const float* g_cams[8] = {};
std::atomic<unsigned> g_camCount{0}, g_camCountLast{0};

void NoteCamera(const float* cam) {
    unsigned n = g_camCount.load();
    for (unsigned i = 0; i < n && i < 8; ++i)
        if (g_cams[i] == cam) return;
    if (n < 8) g_cams[n] = cam;
    g_camCount = n + 1;
}

// One-frame diagnostic dump, armed by the trigger file `lhpvr_camdump` in the
// game folder: logs every BuildView call of the next frame (caller chain,
// camera record address, camera position and axes).
struct DumpEntry {
    void* stack[4];
    unsigned short frames;
    const float* cam;
    float* out;
    float world[16];
    float proj0, proj5;
    float after[16];   // out + 0xC0 (record projection, if out is a camera record)
    bool afterOk;
};

// Copies 16 floats at p with SEH (p may not be readable).
bool SafeRead16(const float* p, float* dst) {
    __try {
        memcpy(dst, p, 16 * sizeof(float));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// A D3D left-handed perspective matrix: m[11] = 1, m[15] = 0, positive scales.
bool LooksLikeProjection(const float* m) {
    return m[0] > 0.05f && m[0] < 50.0f && m[5] > 0.05f && m[5] < 50.0f && m[11] > 0.99f && m[11] < 1.01f &&
           m[15] > -0.01f && m[15] < 0.01f && m[1] == 0.0f && m[4] == 0.0f;
}
std::atomic<bool> g_dumpArmed{false}, g_dumpActive{false};
DumpEntry g_dump[64];
std::atomic<unsigned> g_dumpCount{0};

void RecordDump(float* outView, const float* cameraWorld) {
    const unsigned i = g_dumpCount.fetch_add(1);
    if (i >= 64) return;
    DumpEntry& e = g_dump[i];
    e.frames = CaptureStackBackTrace(1, 4, e.stack, nullptr);
    e.cam = cameraWorld;
    e.out = outView;
    e.afterOk = SafeRead16(outView + 48, e.after);
    memcpy(e.world, cameraWorld, sizeof(e.world));
    const float* proj = reinterpret_cast<const float*>(0x010D47B0);  // current projection global (build 660)
    e.proj0 = proj[0];
    e.proj5 = proj[5];
}

// Camera object layout (build 660, found 2026-12-09 by reading a live camera):
// +0x00 world matrix (the pointer BuildView gets), +0x40 vertical FOV (rad),
// +0x48 height/width ratio, +0x4C near, +0x50 far, +0x60.. frustum data,
// +0x170 view (BuildView's out), +0x1B0/+0x1F0 viewProj, +0x230/+0x270 proj.
constexpr int kFovIdx = 16, kInvAspectIdx = 18;

// Headset lens (Stage 2): the game builds its projection *and* its visibility
// test from these two numbers, so setting them per eye makes both follow the
// headset's field of view. The game's own values are remembered and put back
// when the headset view stops (menus, flat screen).
float g_ourFov = 0.0f, g_ourHw = 0.0f, g_gameFov = 0.0f, g_gameHw = 0.0f;
bool g_haveGameLens = false;
float g_usedFov = 0.0f, g_usedHw = 0.0f;  // the lens the main camera was last left with

void ApplyLens(const float* cameraWorld, bool want, float fov, float hw) {
    float* cam = const_cast<float*>(cameraWorld);
    __try {
        const float cf = cam[kFovIdx], ch = cam[kInvAspectIdx];
        if (!(cf > 0.05f && cf < 3.0f && ch > 0.05f && ch < 5.0f)) return;
        const bool ours = g_ourFov != 0.0f && std::fabs(cf - g_ourFov) < 1e-6f && std::fabs(ch - g_ourHw) < 1e-6f;
        if (!ours) {
            g_gameFov = cf;
            g_gameHw = ch;
            g_haveGameLens = true;
        }
        if (want) {
            cam[kFovIdx] = fov;
            cam[kInvAspectIdx] = hw;
            g_ourFov = fov;
            g_ourHw = hw;
        } else if (ours && g_haveGameLens) {
            cam[kFovIdx] = g_gameFov;
            cam[kInvAspectIdx] = g_gameHw;
        }
        g_usedFov = cam[kFovIdx], g_usedHw = cam[kInvAspectIdx];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// Main scene camera: the first non-local camera of each frame.
SRWLOCK g_mainLock = SRWLOCK_INIT;
const float* g_mainPtr = nullptr;
std::atomic<unsigned> g_stableCameras{0};  // camera count once steady for 30 frames (0 = not yet)
std::atomic<unsigned> g_stableCalls{0};    // BuildView calls per frame, same rule

// Probe (trigger file lhpvr_camhist): log the main camera object's matrices at
// Present for 6 frames, to see which copies hold last frame's camera.
int g_histFrames = 0;
void ProbeHistory() {
    if (g_histFrames == 0) {
        const std::wstring trig = entry::ModDir() + L"\\lhpvr_camhist";
        if (GetFileAttributesW(trig.c_str()) == INVALID_FILE_ATTRIBUTES) return;
        DeleteFileW(trig.c_str());
        g_histFrames = 6;
    }
    --g_histFrames;
    if (!g_mainPtr) return;
    static const int offs[] = {0x170, 0x1B0, 0x1F0, 0x230, 0x270, 0x2B0, 0x2F0, 0x330, 0x370, 0x3B0};
    char line[1400];
    int n = snprintf(line, sizeof(line), "camhist %p:", g_mainPtr);
    for (int o : offs) {
        float m[16];
        if (!SafeRead16(reinterpret_cast<const float*>(reinterpret_cast<const char*>(g_mainPtr) + o), m)) continue;
        n += snprintf(line + n, sizeof(line) - n, " +%X[%.3f %.3f %.3f %.3f]", o, m[0], m[2], m[12], m[14]);
    }
    LOG_I("%s", line);
}
float g_mainThisFrame[16], g_mainLast[16];
// BUG-019 diagnostic: per eye, headset frames in which the game's main camera
// was never rebuilt through our hook (the GPU would then draw with an old view)
std::atomic<unsigned> g_mainReplaced{0};
std::atomic<unsigned> g_wrongGen{0}, g_otherThread{0};
unsigned g_frameGen = 0;          // eye-camera generation this frame should use
DWORD g_presentThread = 0;
unsigned g_eyeWrongGen[2] = {}, g_eyeOtherThread[2] = {};
unsigned g_eyeFrames[2] = {}, g_eyeNoMain[2] = {}, g_eyeNoCalls[2] = {}, g_eyeMultiMain[2] = {};
bool g_haveMainThisFrame = false, g_haveMainLast = false;
const float* g_firstSane = nullptr;
bool g_traceDue = false;
bool g_snapTraceOn = false;  // a snapshot asked for the trace
std::atomic<bool> g_snapTrace{false};
// render.portraits_freeze (PLAYTEST-4m: "The portrait camera should NEVER move,
// regardless of what the player is looking at or doing"): every camera other
// than the main view (and helpers aimed exactly like it) is held at the first
// place and aim the game gave it. The game moving it a little (it follows the
// view the mod hands it, which includes your head) is ignored; a jump of more
// than kRefreezeDist, or the camera unused for a second, means the game reused
// it for something else, and it is held at its new value.
struct Frozen {
    const float* cam = nullptr;
    float m[16];
    DWORD lastSeen = 0;
    float maxMove = 0.0f, maxTurnDot = 1.0f;  // how hard the game tried to move it (logged)
};
Frozen g_frozen[24];
constexpr float kRefreezeDist = 3.0f;
unsigned g_frameNo = 0;  // camera.debug_trace_others: log the other cameras this frame  // first real camera of the frame (fallback main for the next frame)

void NoteNaN(const char* what, float a, float b) {
    static LONG n = 0;
    const LONG k = InterlockedIncrement(&n);
    if (k <= 20 || k % 1000 == 0) LOG_E("camera_hook: %s is not a number (%f, %f) - %ld times so far", what, a, b, k);
}

// The game's screen-rectangle matrix (build 660): SetCamera (0x97F290)
// multiplies every camera's projection by these 16 floats, right after it
// calls BuildView. Identity for the normal views; the moving portraits set it
// so their little set lands on the canvas's rectangle on screen (BUG-015).
float* const kScreenRect = reinterpret_cast<float*>(0x010535A0);
unsigned g_presents = 0;  // frames so far (OnPresent)

bool IsIdentity(const float* m) {
    for (int i = 0; i < 16; ++i)
        if (std::fabs(m[i] - ((i % 5) == 0 ? 1.f : 0.f)) > 1e-5f) return false;
    return true;
}

// Diagnostic (BUG-015): log a non-identity screen rectangle with the code
// addresses on the stack (who asked for it), a few times per session.
void NoteScreenRect(const float* cameraWorld) {
    static int logged = 0;
    static unsigned seen = 0;
    float r[16];
    __try {
        memcpy(r, kScreenRect, sizeof(r));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (IsIdentity(r)) return;
    if (logged >= 12 && (++seen % 400) != 0) return;  // first 12, then every 400th
    ++logged;
    const float* args = reinterpret_cast<const float*>(0x00E3738C);  // last rectangle-builder arguments
    LOG_I("camera_hook: screen rect args %.4f %.4f %.4f %.4f | %.4f %.4f %.4f %.4f (eye %d, frame %u)", args[0], args[1],
          args[2], args[3], args[4], args[5], args[6], args[7], tabletop::FrameEye(), g_presents);
    char trail[256] = "";
    int n = 0, len = 0;
    const DWORD* sp = reinterpret_cast<const DWORD*>(_AddressOfReturnAddress());
    for (int i = 0; i < 400 && n < 14; ++i) {
        const DWORD v = sp[i];
        if (v >= 0x00401000 && v < 0x00C00000) {
            len += snprintf(trail + len, sizeof(trail) - len, " %08lX", v);
            ++n;
        }
    }
    LOG_I("camera_hook: screen rect for camera %p at %.2f %.2f %.2f: sx %.4f sy %.4f ox %.4f oy %.4f (m %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f) stack:%s",
          cameraWorld, cameraWorld[12], cameraWorld[13], cameraWorld[14], r[0], r[5], r[12], r[13], r[0], r[1], r[2],
          r[3], r[4], r[5], r[6], r[7], r[8], r[9], r[10], r[11], r[12], r[13], r[14], r[15], trail);
}

// render.portraits_eye_window (BUG-015). A moving portrait is a window into
// a little set: before drawing it the game copies "the camera set last"
// (SetCamera's copy at 0x010D4580) and its measuring function (0x7B4CF0)
// builds the portrait's camera and screen rectangle from that viewer. In the
// flat game that is the view you see; with alternate-eye frames it is some
// other camera, so the canvas showed the wrong part of the set (and it moved
// with your head). Here we keep each eye's own camera record (taken right
// after SetCamera copies it, with the eye's world matrix put in) and hand that
// to the measuring function on that eye's frames.
constexpr uintptr_t kMeasureRva = 0x007B4CF0 - 0x00400000;
const unsigned char kMeasureSig[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF0, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00};
const unsigned char* const kSetCameraCopy = reinterpret_cast<const unsigned char*>(0x010D4580);
constexpr size_t kCamRecBytes = 0xE4 * 4;  // SetCamera copies 0xE4 dwords
using Measure_t = int(__fastcall*)(void* self, void* edx, void* viewer, void* portraitCam);
Measure_t g_realMeasure = nullptr;
alignas(16) unsigned char g_eyeRec[2][kCamRecBytes];
bool g_eyeRecValid[2] = {false, false};
unsigned g_eyeRecFrame[2] = {0, 0};  // frame number the copy was taken in (only fresh ones are used)
bool g_snapPending = false;  // main camera was just built: take SetCamera's copy at the next call
int g_snapEye = -1;
float g_snapGameWorld[16];  // the main camera's own world matrix (to recognise SetCamera's copy)
float g_snapEyeWorld[16];   // the eye's world matrix to put into our copy
unsigned g_measureSwaps = 0, g_measureKept = 0;

void TakeEyeSnapshot() {
    if (!g_snapPending) return;
    g_snapPending = false;
    if (g_snapEye < 0 || g_snapEye > 1) return;
    __try {
        if (memcmp(kSetCameraCopy, g_snapGameWorld, sizeof(g_snapGameWorld)) != 0) return;  // not via SetCamera
        memcpy(g_eyeRec[g_snapEye], kSetCameraCopy, kCamRecBytes);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    memcpy(g_eyeRec[g_snapEye], g_snapEyeWorld, sizeof(g_snapEyeWorld));
    g_eyeRecValid[g_snapEye] = true;
    g_eyeRecFrame[g_snapEye] = g_presents;
}

int __fastcall HookMeasure(void* self, void* edx, void* viewer, void* portraitCam) {
    const int eye = tabletop::FrameEye();
    if (eye >= 0 && eye <= 1 && g_eyeRecValid[eye] && g_presents - g_eyeRecFrame[eye] <= 4 && live_config::Get()->GetBool("render.portraits_eye_window")) {
        static int logged = 0;
        if (logged++ < 4) {
            const float* v = reinterpret_cast<const float*>(viewer);
            const float* e = reinterpret_cast<const float*>(g_eyeRec[eye]);
            LOG_I("camera_hook: portrait window seen from eye %d at %.2f %.2f %.2f (the game had %.2f %.2f %.2f) (render.portraits_eye_window)",
                  eye, e[12], e[13], e[14], v[12], v[13], v[14]);
        }
        ++g_measureSwaps;
        alignas(16) unsigned char rec[kCamRecBytes];
        memcpy(rec, g_eyeRec[eye], sizeof(rec));
        return g_realMeasure(self, edx, rec, portraitCam);
    }
    ++g_measureKept;
    return g_realMeasure(self, edx, viewer, portraitCam);
}

// render.portraits_eye_window, part 2: portraits drawn through the engine's
// render-pass callback (0x7B5730 -> 0x7B5330) get their screen rectangle from
// the engine before the callback runs. That rectangle is measured on the
// previous frame - with alternate-eye frames, the OTHER eye. So for each
// portrait we hand the game the rectangle it gave us one frame earlier, which
// was measured from this same eye (one headset frame old).
struct RectDelay {
    float key[3];
    float last[16];   // what the game gave last time
    float use[16];    // what we used this frame
    unsigned frame = ~0u;
    bool used = false;
};
RectDelay g_rectDelay[8];
unsigned g_rectDelayed = 0;

bool ReadScreenRect(float* r) {
    __try {
        memcpy(r, kScreenRect, 16 * sizeof(float));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void WriteIdentityRect() {
    __try {
        for (int i = 0; i < 16; ++i) kScreenRect[i] = (i % 5) == 0 ? 1.f : 0.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

void DelayScreenRect(const float* cameraWorld) {
    if (tabletop::FrameEye() < 0) return;
    const int mode = static_cast<int>(live_config::Get()->GetFloat("dev.portrait_rect_mode"));  // BUG-015 test: 1 = full screen
    if (mode == 1) {
        float r0[16];
        if (ReadScreenRect(r0) && !IsIdentity(r0)) WriteIdentityRect();
        return;
    }
    if (!live_config::Get()->GetBool("render.portraits_eye_window")) return;
    float r[16];
    if (!ReadScreenRect(r) || IsIdentity(r)) return;
    RectDelay* e = nullptr;
    RectDelay* oldest = &g_rectDelay[0];
    for (auto& d : g_rectDelay) {
        if (d.frame != ~0u && std::fabs(d.key[0] - cameraWorld[12]) < 1e-3f && std::fabs(d.key[1] - cameraWorld[13]) < 1e-3f &&
            std::fabs(d.key[2] - cameraWorld[14]) < 1e-3f) {
            e = &d;
            break;
        }
        if (d.frame == ~0u || d.frame < oldest->frame) oldest = &d;
    }
    if (!e) {
        e = oldest;
        e->frame = ~0u;
        for (int i = 0; i < 3; ++i) e->key[i] = cameraWorld[12 + i];
    }
    if (e->frame == g_presents) {  // drawn again this frame: same choice as before
        if (e->used) memcpy(kScreenRect, e->use, sizeof(r));
        return;
    }
    e->used = e->frame == g_presents - 1;
    if (e->used) {
        memcpy(e->use, e->last, sizeof(r));
        memcpy(kScreenRect, e->use, sizeof(r));
        ++g_rectDelayed;
    }
    memcpy(e->last, r, sizeof(r));
    e->frame = g_presents;
}

void __cdecl HookBuildView(float* outView, const float* cameraWorld) {
    TakeEyeSnapshot();
    NoteScreenRect(cameraWorld);
    DelayScreenRect(cameraWorld);
    ++g_calls;
    NoteCamera(cameraWorld);
    if (g_dumpActive) RecordDump(outView, cameraWorld);
    const bool local = IsLocalCamera(cameraWorld);
    // the main camera must be a real camera (unit axes): a zeroed record (seen
    // in PLAYTEST-4l) must never become the reference for this frame
    const auto unitRow = [](const float* r) { const float l = r[0] * r[0] + r[1] * r[1] + r[2] * r[2]; return l > 0.98f && l < 1.02f; };
    const bool sane = unitRow(cameraWorld) && unitRow(cameraWorld + 4) && unitRow(cameraWorld + 8);
    // Which camera is the main one: last frame's main camera object if it
    // shows up, or one placed and aimed like it; otherwise (first frames, or
    // the main camera object changed) the first real camera is remembered and
    // taken from the next frame on. A portrait/texture camera drawn before the
    // scene can then never become the reference.
    bool mainCandidate = false;
    if (!g_haveMainThisFrame && !local && sane) {
        if (!g_haveMainLast || cameraWorld == g_mainPtr) {
            mainCandidate = true;
        } else {
            const float* m = g_mainLast;
            const float fwd = cameraWorld[8] * m[8] + cameraWorld[9] * m[9] + cameraWorld[10] * m[10];
            const float dx = cameraWorld[12] - m[12], dy = cameraWorld[13] - m[13], dz = cameraWorld[14] - m[14];
            mainCandidate = fwd > 0.97f && dx * dx + dy * dy + dz * dz < 1.0f;
        }
        if (!mainCandidate && !g_firstSane) g_firstSane = cameraWorld;
    }
    if (mainCandidate) {
        g_mainPtr = cameraWorld;
        memcpy(g_mainThisFrame, cameraWorld, sizeof(g_mainThisFrame));
        g_haveMainThisFrame = true;
    }
    // render.portraits_flat: a camera aimed elsewhere than the main camera
    // (e.g. one painting a Hogwarts moving portrait into a texture) is left
    // exactly as the game made it - moving it with each eye gave the picture
    // inside the frame its own 3D depth (PLAYTEST-4k)
    // render.portraits_flat (PLAYTEST-4l: "completely independent of the rest
    // of the game cameras"): only exact copies of the main camera (same place,
    // same aim) follow the eyes; every other camera keeps the game's values
    bool follows = !local && sane && g_haveMainThisFrame;
    if (follows && cameraWorld != g_mainPtr && live_config::Get()->GetBool("render.portraits_flat")) {
        const float* m = g_mainThisFrame;
        const float fwd = cameraWorld[8] * m[8] + cameraWorld[9] * m[9] + cameraWorld[10] * m[10];
        const float up = cameraWorld[4] * m[4] + cameraWorld[5] * m[5] + cameraWorld[6] * m[6];
        const float dx = cameraWorld[12] - m[12], dy = cameraWorld[13] - m[13], dz = cameraWorld[14] - m[14];
        if (fwd < 0.9999f || up < 0.9999f || dx * dx + dy * dy + dz * dz > 1e-4f) {
            follows = false;
            static const float* seen[16] = {};
            static unsigned nSeen = 0;
            bool known = false;
            for (unsigned i = 0; i < nSeen; ++i) known |= seen[i] == cameraWorld;
            if (!known && nSeen < 16) {
                seen[nSeen++] = cameraWorld;
                LOG_I("camera_hook: camera %p not a copy of the main camera (at %.2f %.2f %.2f, facing %.2f %.2f %.2f) - left as the game made it (render.portraits_flat)",
                      cameraWorld, cameraWorld[12], cameraWorld[13], cameraWorld[14], cameraWorld[8], cameraWorld[9], cameraWorld[10]);
            }
        }
    }
    float frozenView[16];
    const float* useWorld = cameraWorld;
    if (!follows && !local && sane && g_haveMainThisFrame && tabletop::Active() &&
        live_config::Get()->GetBool("render.portraits_freeze")) {
        const float* m = g_mainThisFrame;
        const float fwdMain = cameraWorld[8] * m[8] + cameraWorld[9] * m[9] + cameraWorld[10] * m[10];
        if (fwdMain < 0.99f) {  // helpers aimed like the main view keep following it
            const DWORD now = GetTickCount();
            Frozen* f = nullptr;
            Frozen* spare = nullptr;
            for (auto& e : g_frozen) {
                if (e.cam == cameraWorld) f = &e;
                else if (!spare && (!e.cam || now - e.lastSeen > 1000)) spare = &e;
            }
            bool fresh = false;
            if (f) {
                const float dx = cameraWorld[12] - f->m[12], dy = cameraWorld[13] - f->m[13], dz = cameraWorld[14] - f->m[14];
                const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
                if (now - f->lastSeen > 1000 || d > kRefreezeDist) {
                    fresh = true;
                } else {
                    const float dot = cameraWorld[8] * f->m[8] + cameraWorld[9] * f->m[9] + cameraWorld[10] * f->m[10];
                    if (d > f->maxMove) f->maxMove = d;
                    if (dot < f->maxTurnDot) f->maxTurnDot = dot;
                }
            } else if (spare) {
                f = spare;
                fresh = true;
            }
            if (f) {
                if (fresh) {
                    f->cam = cameraWorld;
                    memcpy(f->m, cameraWorld, sizeof(f->m));
                    f->maxMove = 0.0f, f->maxTurnDot = 1.0f;
                    static unsigned n = 0;
                    if (++n <= 40)
                        LOG_I("camera_hook: portrait/other camera %p held at %.2f %.2f %.2f facing %.2f %.2f %.2f (render.portraits_freeze)",
                              cameraWorld, cameraWorld[12], cameraWorld[13], cameraWorld[14], cameraWorld[8], cameraWorld[9], cameraWorld[10]);
                }
                f->lastSeen = now;
                memcpy(frozenView, f->m, sizeof(frozenView));
                useWorld = frozenView;
            }
        }
    }
    if (g_traceDue && (g_snapTraceOn || live_config::Get()->GetBool("camera.debug_trace_others")) && sane) {
        const float* m = g_mainThisFrame;
        LOG_I("camtrace: %s%p at %.3f %.3f %.3f fwd %.3f %.3f %.3f fov %.3f hw %.3f | main %p at %.3f %.3f %.3f fwd %.3f %.3f %.3f fov %.3f",
              local ? "HUD " : (follows ? "eye " : "game "), cameraWorld, cameraWorld[12], cameraWorld[13], cameraWorld[14], cameraWorld[8], cameraWorld[9], cameraWorld[10],
              cameraWorld[kFovIdx], cameraWorld[kInvAspectIdx], g_mainPtr, m[12], m[13], m[14], m[8], m[9], m[10], m[kFovIdx]);
    }
    if (follows) {
        // vr.headset_lens (default on): the game draws with the headset's field
        // of view. Off (BUG-010 test): the game keeps its own (picture zoomed in)
        float fov = 0.0f, hw = 0.0f;
        const bool lens = tabletop::Lens(fov, hw) && live_config::Get()->GetBool("vr.headset_lens");
        if (lens && !(std::isfinite(fov) && std::isfinite(hw))) NoteNaN("headset lens", fov, hw);
        ApplyLens(cameraWorld, lens && std::isfinite(fov) && std::isfinite(hw), fov, hw);
    }
    const bool mainOnly = live_config::Get()->GetBool("table.debug_main_only");  // BUG-010 test
    if (follows && tabletop::Active() && (!mainOnly || memcmp(cameraWorld, g_mainThisFrame, 16 * sizeof(float)) == 0)) {
        float replaced[16];
        tabletop::Replace(cameraWorld, g_mainThisFrame, replaced);
        g_real(outView, replaced);
        if (cameraWorld == g_mainPtr) {  // BUG-019 diagnostic
            ++g_mainReplaced;
            const unsigned gen = tabletop::LastReplaceGeneration();
            if (gen != g_frameGen) g_wrongGen.fetch_add(1);
            if (GetCurrentThreadId() != g_presentThread) g_otherThread.fetch_add(1);
        }
        if (cameraWorld == g_mainPtr && tabletop::FrameEye() >= 0) {
            g_snapPending = true;
            g_snapEye = tabletop::FrameEye();
            memcpy(g_snapGameWorld, cameraWorld, sizeof(g_snapGameWorld));
            memcpy(g_snapEyeWorld, replaced, sizeof(g_snapEyeWorld));
        }
    } else {
        g_real(outView, useWorld);
    }
    if (!local) {  // BUG-010: never hand the game a broken (NaN/infinite) view
        bool ok = true;
        for (int i = 0; i < 16; ++i) ok &= std::isfinite(outView[i]) != 0;
        if (!ok) NoteNaN(tabletop::Active() ? "table view" : "game view", outView[12], outView[13]);
    }
    if (!local && cameraWorld == g_mainPtr) motion_blur::NoteMainView(outView);
    const auto cfg = live_config::Get();
    const float raise = static_cast<float>(cfg->GetFloat("camera.debug_raise"));
    if (raise != 0.0f && !local) RaiseView(outView, raise);
}

}  // namespace

void Snapshot() {
    g_dumpArmed = true;
    g_snapTrace = true;
}

bool Install() {
    if (g_installed) return true;
    if (!live_config::Get()->GetBool("features.camera_hook")) {
        LOG_I("camera_hook: off (features.camera_hook = false)");
        return false;
    }
    if (!entry::KnownBuild()) {
        LOG_I("camera_hook: skipped (not a known game build - game-specific hooks need build 660)");
        return false;
    }
    auto* target = reinterpret_cast<unsigned char*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + kBuildViewRva);
    if (IsBadReadPtr(target, sizeof(kBuildViewSig)) || memcmp(target, kBuildViewSig, sizeof(kBuildViewSig)) != 0) {
        LOG_E("camera_hook: BuildView signature mismatch at %p - not hooking (different game build?)", target);
        return false;
    }
    MH_STATUS s = MH_CreateHook(target, reinterpret_cast<void*>(&HookBuildView), reinterpret_cast<void**>(&g_real));
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK) {
        LOG_E("camera_hook: hook failed: %s", MH_StatusToString(s));
        return false;
    }
    g_installed = true;
    LOG_I("camera_hook: BuildView hooked at %p", target);
    auto* measure = reinterpret_cast<unsigned char*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + kMeasureRva);
    if (IsBadReadPtr(measure, sizeof(kMeasureSig)) || memcmp(measure, kMeasureSig, sizeof(kMeasureSig)) != 0) {
        LOG_E("camera_hook: portrait measuring code not as expected at %p - render.portraits_eye_window unavailable", measure);
    } else if (MH_CreateHook(measure, reinterpret_cast<void*>(&HookMeasure), reinterpret_cast<void**>(&g_realMeasure)) != MH_OK ||
               MH_EnableHook(measure) != MH_OK) {
        LOG_E("camera_hook: portrait measuring hook failed - render.portraits_eye_window unavailable");
    } else {
        LOG_I("camera_hook: portrait measuring code hooked at %p (render.portraits_eye_window)", measure);
    }
    return true;
}

bool Installed() { return g_installed; }
bool UsedLens(float& fovV, float& hOverW) {
    if (!(g_usedFov > 0.0f && g_usedHw > 0.0f)) return false;
    fovV = g_usedFov;
    hOverW = g_usedHw;
    return true;
}

bool GameLens(float& fovV, float& hOverW) {
    if (!g_haveGameLens) return false;
    fovV = g_gameFov;
    hOverW = g_gameHw;
    return true;
}
unsigned CallsLastFrame() { return g_callsLast; }
unsigned CamerasLastFrame() { return g_camCountLast; }
unsigned StableCameras() { return g_stableCameras.load(); }

bool NonInteractive() {
    constexpr unsigned kGameplayCameras = 12;  // D-006 + 2026-12-12: dormitory gameplay = 14
    const unsigned cams = g_stableCameras.load();
    return cams != 0 && cams < kGameplayCameras && CamerasLastFrame() < kGameplayCameras;
}

bool InCauldron() {  // drawing thread, every frame (tabletop and cutscene_ff both ask each Present)
    static view_align::CauldronTracker tracker;
    return tracker.Update(g_stableCalls.load(), g_stableCameras.load());
}

bool InIntro() {  // drawing thread, every frame (tabletop asks each Present)
    static view_align::IntroTracker tracker;
    return tracker.Update(g_stableCalls.load(), g_stableCameras.load());
}

bool InLevelCutscene() {
    const unsigned cams = g_stableCameras.load(), now = CamerasLastFrame();
    return cams >= 8 && cams <= 9 && now >= 8 && now <= 9;
}

bool InCutscene() {
    // story cutscenes: 14 or 12 BuildView calls, 7 cameras; the pause menu is
    // 17/7, menus 16/7, loading 16/10, title 10-11/5 (D-006, 2026-12-12 logs)
    const unsigned cams = g_stableCameras.load(), calls = g_stableCalls.load();
    return view_align::IsCutscenePattern(calls, cams) && CamerasLastFrame() <= 7;
}

unsigned StableCalls() { return g_stableCalls.load(); }

bool MainCameraWorld(float out[16]) {
    AcquireSRWLockShared(&g_mainLock);
    const bool ok = g_haveMainLast;
    if (ok) memcpy(out, g_mainLast, sizeof(g_mainLast));
    ReleaseSRWLockShared(&g_mainLock);
    return ok;
}

void FlushDump() {
    const unsigned n = g_dumpCount.load() < 64 ? g_dumpCount.load() : 64;
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    LOG_I("camdump: %u BuildView calls this frame (exe base %p)", g_dumpCount.load(), reinterpret_cast<void*>(base));
    for (unsigned i = 0; i < n; ++i) {
        const DumpEntry& e = g_dump[i];
        char chain[128] = {};
        int len = 0;
        for (unsigned f = 0; f < e.frames && len < 100; ++f)
            len += snprintf(chain + len, sizeof(chain) - len, "%s%p", f ? "<" : "", e.stack[f]);
        const float* w = e.world;
        LOG_I("camdump %2u cam=%p pos=(%.2f %.2f %.2f) fwd=(%.2f %.2f %.2f) up=(%.2f %.2f %.2f) proj=(%.3f %.3f) from %s",
              i, e.cam, w[12], w[13], w[14], w[8], w[9], w[10], w[4], w[5], w[6], e.proj0, e.proj5, chain);
        const float* a = e.after;
        if (e.afterOk)
            LOG_I("camdump %2u   out=%p out+C0: %.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f | %.3f %.3f %.4f %.3f | %.3f %.3f %.4f %.3f%s",
                  i, e.out, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13],
                  a[14], a[15], LooksLikeProjection(a) ? "  <- projection" : "");
        else
            LOG_I("camdump %2u   out=%p (out+C0 unreadable)", i, e.out);
    }
}

void PollDumpTrigger() {
    static DWORD lastPoll = 0;
    const DWORD now = GetTickCount();
    if (now - lastPoll < 250) return;
    lastPoll = now;
    const std::wstring path = entry::ModDir() + L"\\lhpvr_camdump";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    DeleteFileW(path.c_str());
    g_dumpArmed = true;
}

void OnPresent() {
    TakeEyeSnapshot();  // the main camera may have been the frame's last
    ++g_presents;
    if (g_presents % 3600 == 0 && (g_measureSwaps || g_measureKept)) {
        LOG_I("camera_hook: portraits measured from the eye's own camera %u times, from the game's %u times (last minute)",
              g_measureSwaps, g_measureKept);
        g_measureSwaps = g_measureKept = 0;
    }
    if (g_presents % 3600 == 0 && g_rectDelayed) {
        LOG_I("camera_hook: %u portrait rectangles taken from the same eye's previous frame (last minute) (render.portraits_eye_window)",
              g_rectDelayed);
        g_rectDelayed = 0;
    }
    ProbeHistory();
    // dump state machine: armed -> active for one full frame -> flushed
    if (g_dumpActive) {
        g_dumpActive = false;
        FlushDump();
    } else if (g_dumpArmed) {
        g_dumpArmed = false;
        g_dumpCount = 0;
        g_dumpActive = true;
    } else {
        PollDumpTrigger();
    }
    {
        AcquireSRWLockExclusive(&g_mainLock);
        if (g_haveMainThisFrame) {
            memcpy(g_mainLast, g_mainThisFrame, sizeof(g_mainLast));
            g_haveMainLast = true;
        } else if (g_firstSane) {
            // no camera matched last frame's main (a cut to a new camera
            // object): take this frame's first real camera from now on
            g_mainPtr = g_firstSane;
            if (!SafeRead16(g_firstSane, g_mainLast)) g_haveMainLast = false;
            static unsigned n = 0;
            if (++n <= 20) LOG_I("camera_hook: main camera changed to %p (no camera matched the last one)", g_firstSane);
        } else {
            g_haveMainLast = false;
        }
        g_firstSane = nullptr;
        g_haveMainThisFrame = false;
        {   // every 10 s: how much the game tried to move the held cameras
            static DWORD lastReport = GetTickCount();
            const DWORD nowR = GetTickCount();
            if (nowR - lastReport >= 10000) {
                lastReport = nowR;
                for (auto& e : g_frozen) {
                    if (!e.cam || nowR - e.lastSeen > 1000) continue;
                    if (e.maxMove > 0.001f || e.maxTurnDot < 0.99999f)
                        LOG_I("camera_hook: held camera %p - the game tried to move it %.3f units / %.1f deg (kept still)", e.cam, e.maxMove,
                              std::acos(e.maxTurnDot < -1.0f ? -1.0f : (e.maxTurnDot > 1.0f ? 1.0f : e.maxTurnDot)) * 57.2958f);
                    e.maxMove = 0.0f, e.maxTurnDot = 1.0f;
                }
            }
        }
        static DWORD lastTrace = 0;
        static int traceLeft = 0;
        const DWORD nowT = GetTickCount();
        if (nowT - lastTrace >= 2000) lastTrace = nowT, traceLeft = 4;  // 4 frames in a row (both eyes, twice)
        if (g_snapTrace.exchange(false)) traceLeft = 6, g_snapTraceOn = true;  // snapshot: trace these frames whatever the setting
        g_traceDue = traceLeft-- > 0;
        if (traceLeft <= 0) g_snapTraceOn = false;
        ReleaseSRWLockExclusive(&g_mainLock);
    }
    {
        const unsigned mains = g_mainReplaced.exchange(0);
        const int e = tabletop::FrameEye();  // the frame just finished (tabletop moves on after us)
        const unsigned wrong = g_wrongGen.exchange(0), other = g_otherThread.exchange(0);
        if (e == 0 || e == 1) {
            if (wrong) ++g_eyeWrongGen[e];
            if (other) ++g_eyeOtherThread[e];
            ++g_eyeFrames[e];
            if (mains == 0) ++g_eyeNoMain[e];
            if (g_calls.load() == 0) ++g_eyeNoCalls[e];
            if (mains > 1) ++g_eyeMultiMain[e];
        }
        static DWORD last = GetTickCount();
        const DWORD now = GetTickCount();
        if (now - last >= 10000) {
            last = now;
            if (g_eyeFrames[0] + g_eyeFrames[1])
                LOG_I("camera_hook: headset frames without the main camera rebuilt: left %u of %u (no BuildView at all %u, main twice+ %u), right %u of %u (%u, %u)",
                      g_eyeNoMain[0], g_eyeFrames[0], g_eyeNoCalls[0], g_eyeMultiMain[0], g_eyeNoMain[1], g_eyeFrames[1],
                      g_eyeNoCalls[1], g_eyeMultiMain[1]);
            if (g_eyeFrames[0] + g_eyeFrames[1])
                LOG_I("camera_hook: headset frames drawn with another frame's eye camera: left %u, right %u; main camera built off the drawing thread: left %u, right %u",
                      g_eyeWrongGen[0], g_eyeWrongGen[1], g_eyeOtherThread[0], g_eyeOtherThread[1]);
            for (int k = 0; k < 2; ++k)
                g_eyeFrames[k] = g_eyeNoMain[k] = g_eyeNoCalls[k] = g_eyeMultiMain[k] = g_eyeWrongGen[k] = g_eyeOtherThread[k] = 0;
        }
    }
    g_callsLast = g_calls.exchange(0);
    g_presentThread = GetCurrentThreadId();
    g_frameGen = tabletop::ViewGeneration() + 1;  // tabletop::OnPresent (right after us) sets the next frame's camera
    g_camCountLast = g_camCount.exchange(0);
    // Debug: log each time the per-frame camera pattern settles on a new value
    // (used to tell gameplay, cutscenes and menus apart).
    static unsigned shown = ~0u, candidate = ~0u, stable = 0;
    const unsigned key = (g_callsLast.load() << 8) | (g_camCountLast.load() & 0xFF);
    if (key == candidate) {
        if (stable >= 29) g_stableCameras = key & 0xFF, g_stableCalls = key >> 8;
        if (++stable == 30 && key != shown) {
            shown = key;
            LOG_D("camera_hook: pattern now %u BuildView calls/frame, %u cameras", key >> 8, key & 0xFF);
        }
    } else {
        candidate = key;
        stable = 0;
    }
}

}  // namespace lhpvr::camera_hook
