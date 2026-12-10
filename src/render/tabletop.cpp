#include "render/tabletop.h"

#include <windows.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "core/config.h"
#include "core/time_scale.h"
#include "core/entry.h"
#include "core/table_math.h"
#include "diagnostics/log.h"
#include "render/camera_hook.h"
#include "render/view_math.h"
#include "vr/xr_bridge.h"

namespace lhpvr::tabletop {
namespace {

// Game build 660: world matrix of the character the player controls (follows
// character switching), in the exe's data section. Found with the mem_scan
// tool by walking the character around; see TARGET_PROFILE.
constexpr uintptr_t kPlayerWorld = 0x00F1E02C;
constexpr float kSnapUnits = 8.0f;  // farther than this = teleport/level change: jump, don't glide

SRWLOCK g_lock = SRWLOCK_INIT;
bool g_active = false;
float g_view[16];  // camera world matrix to use this frame
float g_tableYaw = 0.0f, g_gameYaw = 0.0f;
bool g_haveYaws = false;

table::Vec3 g_anchor;
bool g_anchorValid = false;
LARGE_INTEGER g_lastTick{};

// Headset: where the table sits in the room, and the lens for the next eye.
table::RoomTable g_room;
bool g_roomValid = false;
uint32_t g_roomGeneration = 0;
bool g_lensValid = false;
float g_lensFov = 0.0f, g_lensHw = 0.0f;

std::atomic<bool> g_recenterAsked{false};

// Recenter: controller combo (RequestRecenter) or the file `lhpvr_recenter`.
bool RecenterRequested() {
    if (g_recenterAsked.exchange(false)) return true;
    static DWORD lastPoll = 0;
    const DWORD now = time_scale::RealTicks();
    if (now - lastPoll < 250) return false;
    lastPoll = now;
    const std::wstring path = entry::ModDir() + L"\\lhpvr_recenter";
    if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    DeleteFileW(path.c_str());
    return true;
}

bool ReadPlayer(table::Vec3& out) {
    float m[16];
    __try {
        memcpy(m, reinterpret_cast<const void*>(kPlayerWorld), sizeof(m));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    for (float v : m)
        if (!(v == v) || v > 1e6f || v < -1e6f) return false;
    if (m[15] != 1.0f) return false;
    if (m[12] == 0.0f && m[13] == 0.0f && m[14] == 0.0f) return false;
    out = {m[12], m[13], m[14]};
    return true;
}

}  // namespace

void OnPresent() {
    const auto cfg = live_config::Get();
    const bool want = cfg->GetBool("features.tabletop") && camera_hook::Installed() && entry::KnownBuild();
    float game[16];
    const bool haveGame = camera_hook::MainCameraWorld(game);

    LARGE_INTEGER now, freq;
    now.QuadPart = time_scale::RealQpc();  // real time: the table never speeds up with fast-forward
    QueryPerformanceFrequency(&freq);
    float dt = g_lastTick.QuadPart ? static_cast<float>(now.QuadPart - g_lastTick.QuadPart) / freq.QuadPart : 0.0f;
    g_lastTick = now;
    if (dt < 0.0f || dt > 0.25f) dt = 0.25f;

    table::Vec3 player;
    const bool havePlayer = want && ReadPlayer(player);
    if (havePlayer) {
        const float scale = static_cast<float>(cfg->GetFloat("table.world_scale"));
        const float deadzone = static_cast<float>(cfg->GetFloat("table.follow_deadzone_m")) / scale;
        const bool jumped = table::Follow(g_anchor, g_anchorValid, player, dt,
                                          static_cast<float>(cfg->GetFloat("table.follow_speed")), deadzone, kSnapUnits);
        if (jumped && haveGame) {
            g_tableYaw = table::YawOf(game);
            LOG_I("tabletop: table placed at (%.2f %.2f %.2f), heading %.0f deg", g_anchor.x, g_anchor.y, g_anchor.z,
                  g_tableYaw * 57.29578f);
        }
    }

    const bool active = want && g_anchorValid;
    xr_bridge::SetWantStereo(active);
    const xr_bridge::EyeTarget eye = xr_bridge::NextEye();
    const float scale = static_cast<float>(cfg->GetFloat("table.world_scale"));
    const float d = static_cast<float>(cfg->GetFloat("table.preview_distance_m"));
    const float h = static_cast<float>(cfg->GetFloat("table.preview_height_m"));
    float axes[9];
    if (eye.valid) table::XrQuatToLhAxes(eye.quat[0], eye.quat[1], eye.quat[2], eye.quat[3], axes);
    if (eye.valid && eye.stereo && (!g_roomValid || eye.recenterGeneration != g_roomGeneration || RecenterRequested())) {
        const table::Vec3 head = table::XrToLh(eye.headPos[0], eye.headPos[1], eye.headPos[2]);
        g_room = table::PlaceTable(head, axes, d, h);
        g_roomValid = true;
        g_roomGeneration = eye.recenterGeneration;
        LOG_I("tabletop: table placed in the room at (%.2f %.2f %.2f) m, heading %.0f deg (head at %.2f %.2f %.2f)",
              g_room.center.x, g_room.center.y, g_room.center.z, g_room.yaw * 57.29578f, head.x, head.y, head.z);
    }

    AcquireSRWLockExclusive(&g_lock);
    g_active = active;
    g_lensValid = false;
    if (g_active && eye.valid && eye.stereo) {
        // vr.debug_same_eyes: both eyes from the head centre (no 3D) - diagnostic only
        const float* ep = live_config::Get()->GetBool("vr.debug_same_eyes") ? eye.headPos : eye.pos;
        const table::Vec3 p = table::XrToLh(ep[0], ep[1], ep[2]);
        table::EyeCamera(g_view, g_anchor, g_tableYaw, scale, g_room, p, axes);
        g_lensValid = table::LensFromFov(eye.fov[0], eye.fov[1], eye.fov[2], eye.fov[3], g_lensFov, g_lensHw);
    } else if (g_active) {
        table::TableCamera(g_view, g_anchor, g_tableYaw, scale, {0.0f, h, -d}, 0.0f, std::atan2(h, d));
    }
    g_haveYaws = g_active && haveGame;
    if (haveGame) g_gameYaw = table::YawOf(game);
    ReleaseSRWLockExclusive(&g_lock);
}

bool Active() {
    AcquireSRWLockShared(&g_lock);
    const bool a = g_active;
    ReleaseSRWLockShared(&g_lock);
    return a;
}

void Replace(const float* gameCam, const float* frameMain, float* out) {
    AcquireSRWLockShared(&g_lock);
    if (memcmp(gameCam, frameMain, 16 * sizeof(float)) == 0) {
        memcpy(out, g_view, 16 * sizeof(float));
    } else {
        // keep this pass's offset from the main camera: out = cam * inverse(main) * view
        float inv[16], rel[16];
        InvertRigid(inv, frameMain);
        MatMul(rel, gameCam, inv);
        MatMul(out, rel, g_view);
    }
    ReleaseSRWLockShared(&g_lock);
}

void RequestRecenter() {
    g_recenterAsked = true;
    LOG_I("tabletop: recenter requested");
}

bool Lens(float& fovV, float& hOverW) {
    AcquireSRWLockShared(&g_lock);
    const bool ok = g_active && g_lensValid;
    fovV = g_lensFov;
    hOverW = g_lensHw;
    ReleaseSRWLockShared(&g_lock);
    return ok;
}

bool Headings(float& tableYaw, float& gameYaw) {
    AcquireSRWLockShared(&g_lock);
    const bool ok = g_haveYaws;
    tableYaw = g_tableYaw;
    gameYaw = g_gameYaw;
    ReleaseSRWLockShared(&g_lock);
    return ok;
}

}  // namespace lhpvr::tabletop
