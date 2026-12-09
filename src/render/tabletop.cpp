#include "render/tabletop.h"

#include <windows.h>

#include <cmath>
#include <cstring>

#include "core/config.h"
#include "core/entry.h"
#include "core/table_math.h"
#include "diagnostics/log.h"
#include "render/camera_hook.h"
#include "render/view_math.h"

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
    QueryPerformanceCounter(&now);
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

    AcquireSRWLockExclusive(&g_lock);
    g_active = want && g_anchorValid;
    if (g_active) {
        const float scale = static_cast<float>(cfg->GetFloat("table.world_scale"));
        const float d = static_cast<float>(cfg->GetFloat("table.preview_distance_m"));
        const float h = static_cast<float>(cfg->GetFloat("table.preview_height_m"));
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

bool Headings(float& tableYaw, float& gameYaw) {
    AcquireSRWLockShared(&g_lock);
    const bool ok = g_haveYaws;
    tableYaw = g_tableYaw;
    gameYaw = g_gameYaw;
    ReleaseSRWLockShared(&g_lock);
    return ok;
}

}  // namespace lhpvr::tabletop
