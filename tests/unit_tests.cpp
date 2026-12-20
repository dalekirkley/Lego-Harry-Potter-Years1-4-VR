// Unit checks for pure logic: config parsing/validation and hashing.
// Run: build\bin\Release\unit_tests.exe  (exit code 0 = all passed)
#include "input/vr_gamepad.h"
#undef near  // <windows.h> (via xinput) defines these as empty
#undef far
#include <cstdio>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/version_check.h"
#include "render/ctab.h"
#include "render/shader_pairs.h"
#include "render/view_math.h"
#include "input/press_script.h"
#include "core/time_scale.h"
#include "core/table_math.h"
#include "core/view_align.h"
#include "core/pcconfig.h"

#include <cmath>
#include <cstring>
#include "schema_gen.h"

static int g_failed = 0, g_passed = 0;
#define CHECK(cond)                                                    \
    do {                                                               \
        if (cond) ++g_passed;                                          \
        else { ++g_failed; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

using namespace lhpvr;
constexpr size_t N = sizeof(kSchema) / sizeof(kSchema[0]);

static Config P(const std::string& text, std::vector<std::string>* w = nullptr) {
    std::vector<std::string> tmp;
    return Config::Parse(text, kSchema, N, w ? *w : tmp);
}

int main() {
    // Defaults come from schema.json
    {
        Config c = Config::Defaults(kSchema, N);
        CHECK(c.GetBool("features.vr_enabled") == true);
        CHECK(c.GetBool("features.stage0_marker") == true);
        CHECK(c.GetBool("core.allow_unknown_exe") == false);
        CHECK(c.GetString("input.dominant_hand") == "left");
        CHECK(c.GetFloat("table.world_scale") == 0.1);
        CHECK(c.All().size() == N);
    }
    // Valid values parse; case, spacing, comments, BOM and sections tolerated
    {
        std::vector<std::string> w;
        Config c = P("\xEF\xBB\xBF# comment\n[Features]\nFeatures.VR_Enabled = Off ; inline\n"
                     "input.dominant_hand=RIGHT\ntable.world_scale = 0.5\n",
                     &w);
        CHECK(w.empty());
        CHECK(c.GetBool("features.vr_enabled") == false);
        CHECK(c.GetString("input.dominant_hand") == "right");
        CHECK(c.GetFloat("table.world_scale") == 0.5);
    }
    // Bad values -> default + one warning each, never a crash
    {
        std::vector<std::string> w;
        Config c = P("table.world_scale = 7\ninput.dominant_hand = middle\nfeatures.vr_enabled = maybe\n"
                     "table.follow_speed = fast\nno_equals_here\nmystery.key = 1\n",
                     &w);
        CHECK(w.size() == 6);
        CHECK(c.GetFloat("table.world_scale") == 0.1);
        CHECK(c.GetString("input.dominant_hand") == "left");
        CHECK(c.GetBool("features.vr_enabled") == true);
        CHECK(c.GetFloat("table.follow_speed") == 0.5);
    }
    // Range edges are inclusive
    {
        std::vector<std::string> w;
        Config c = P("table.world_scale = 0.02\ntable.height_offset_m = -0.5\n", &w);
        CHECK(w.empty());
        CHECK(c.GetFloat("table.height_offset_m") == -0.5);
    }
    // Default ini text round-trips with no warnings
    {
        std::vector<std::string> w;
        Config c = P(Config::DefaultIniText(kSchema, N), &w);
        CHECK(w.empty());
        CHECK(c.All() == Config::Defaults(kSchema, N).All());
    }
    // SHA-256 known-answer test ("abc")
    CHECK(Sha256Bytes("abc", 3) == "BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");
    // Known build table
    CHECK(FindKnownBuild("6EE3DC4C3062972545F9FF4C3F6707E5D493A42E8E15FAF1452ABBE509854B00") != nullptr);
    CHECK(FindKnownBuild("00") == nullptr);

    // CTAB parser on hand-built vs_3_0 bytecode: two float4 constants + one sampler
    {
        std::vector<uint32_t> payload(7 + 3 * 5 + 8, 0);  // header, 3 infos, name bytes
        uint8_t* base = reinterpret_cast<uint8_t*>(payload.data());
        const uint32_t infoOff = 28, nameOff = 28 + 3 * 20;
        uint32_t hdr[7] = {28, 0, 0xFFFE0300, 3, infoOff, 0, 0};
        memcpy(base, hdr, sizeof(hdr));
        auto info = [&](int i, uint32_t name, uint16_t set, uint16_t reg, uint16_t cnt) {
            uint8_t* p = base + infoOff + i * 20;
            memcpy(p, &name, 4);
            memcpy(p + 4, &set, 2);
            memcpy(p + 6, &reg, 2);
            memcpy(p + 8, &cnt, 2);
        };
        info(0, nameOff, 2, 4, 4);       // "vs_view" c4..c7
        info(1, nameOff + 8, 3, 0, 1);   // sampler -> ignored
        info(2, nameOff + 12, 2, 8, 4);  // "proj"   c8..c11
        memcpy(base + nameOff, "vs_view\0smp\0proj\0", 17);
        std::vector<uint32_t> code = {0xFFFE0300};
        const uint32_t len = static_cast<uint32_t>(payload.size() + 1);
        code.push_back(0xFFFE | (len << 16));
        code.push_back(0x42415443);
        code.insert(code.end(), payload.begin(), payload.end());
        code.push_back(0x02000001);  // some instruction token
        code.push_back(0x0000FFFF);  // END
        const size_t size = ShaderBytecodeSize(code.data(), code.size() * 4 + 64);
        CHECK(size == code.size() * 4);
        auto c = ParseShaderConstantTable(code.data(), size);
        CHECK(c.size() == 2);
        CHECK(c.size() == 2 && c[0].name == "vs_view" && c[0].registerIndex == 4 && c[0].registerCount == 4);
        CHECK(c.size() == 2 && c[1].name == "proj" && c[1].registerIndex == 8);
        // Truncated bytecode must not crash or read past the end
        CHECK(ParseShaderConstantTable(code.data(), 12).empty());
        CHECK(ShaderBytecodeSize(code.data(), 12) == 0);
    }

    // View math, using a real view matrix captured from the game (title screen)
    {
        const float v[16] = {0.89711f, -0.10780f, 0.42845f, 0, 0.0f, 0.96977f, 0.24400f, 0,
                             -0.44180f, -0.21890f, 0.87000f, 0, 5.87057f, -16.91094f, 58.40990f, 1};
        auto near = [](float a, float b) { return std::fabs(a - b) < 2e-3f; };
        // InvertRigid(V) * V == identity
        float inv[16], id[16];
        InvertRigid(inv, v);
        MatMul(id, inv, v);
        bool ok = true;
        for (int i = 0; i < 16; ++i) ok &= near(id[i], (i % 5 == 0) ? 1.f : 0.f);
        CHECK(ok);
        // Raising by r moves the camera's world position (row 3 of the inverse) by exactly +r in Y
        float raised[16];
        memcpy(raised, v, sizeof(v));
        RaiseView(raised, 2.5f);
        float camBefore[16], camAfter[16];
        InvertRigid(camBefore, v);
        InvertRigid(camAfter, raised);
        CHECK(near(camAfter[12], camBefore[12]) && near(camAfter[13], camBefore[13] + 2.5f) &&
              near(camAfter[14], camBefore[14]));
        // ...and doesn't change where it looks (rotation rows untouched)
        CHECK(memcmp(raised, v, 12 * sizeof(float)) == 0);
    }

    // Button press scripts (dev input injection)
    {
        using namespace lhpvr::press;
        std::vector<Step> s;
        std::string err;
        CHECK(Parse("start:400 wait:1000\r\na+b", s, err));
        // start(400) gap(150) wait(1000) a+b(120) gap(150)
        CHECK(s.size() == 5 && TotalMs(s) == 1820);
        CHECK(ButtonsAt(s, 0) == 0x0010 && ButtonsAt(s, 399) == 0x0010 && ButtonsAt(s, 400) == 0);
        CHECK(ButtonsAt(s, 1550) == 0x3000 && ButtonsAt(s, 1820) == 0);
        CHECK(!Parse("start jump", s, err) && err.find("jump") != std::string::npos);
        CHECK(!Parse("wait", s, err));
        CHECK(Parse("  ", s, err) && s.empty());
    }

    // Fast-forward clock: speeds up from the change point and never jumps
    {
        lhpvr::time_scale::Clock c{1000, 1000, 1.0};
        CHECK(c.At(1500) == 1500);
        c.SetScale(2000, 8.0);
        CHECK(c.At(2000) == 2000 && c.At(2100) == 2800);
        c.SetScale(2100, 1.0);
        CHECK(c.At(2100) == 2800 && c.At(2200) == 2900);
    }

    auto near = [](float a, float b) { return std::fabs(a - b) < 2e-3f; };

    // Thumbstick tokens in press scripts
    {
        using namespace lhpvr::press;
        std::vector<Step> s;
        std::string err;
        CHECK(Parse("lup+a:300", s, err) && ButtonsAt(s, 0) == (kStickUp | 0x1000));
    }

    // HUD "local" cameras vs the main scene camera (values from real dumps)
    {
        const float hud[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0.36f, -0.35f, 1};
        const float scene[16] = {-0.606f, 0, -0.796f, 0, 0.091f, 0.993f, -0.069f, 0, 0.790f, -0.115f, -0.602f, 0,
                                 -2.296f, 0.626f, -2.125f, 1};
        float farIdentity[16];
        memcpy(farIdentity, hud, sizeof(hud));
        farIdentity[12] = 30;
        CHECK(IsLocalCamera(hud) && !IsLocalCamera(scene) && !IsLocalCamera(farIdentity));
    }

    // Tabletop math
    {
        using namespace lhpvr::table;
        // yaw read back from a built camera; axes are right x up = forward (left-handed)
        float cam[16];
        CameraWorld(cam, 0.7f, 0.4f, {1, 2, 3});
        CHECK(near(YawOf(cam), 0.7f));
        const float cx = cam[1] * cam[6] - cam[2] * cam[5], cy = cam[2] * cam[4] - cam[0] * cam[6],
                    cz = cam[0] * cam[5] - cam[1] * cam[4];
        CHECK(near(cx, cam[8]) && near(cy, cam[9]) && near(cz, cam[10]));
        CHECK(cam[9] < 0);  // positive pitch looks down
        // the real scene camera from the dump has yaw atan2(0.790, -0.602)
        const float scene[16] = {-0.606f, 0, -0.796f, 0, 0.091f, 0.993f, -0.069f, 0, 0.790f, -0.115f, -0.602f, 0,
                                 -2.296f, 0.626f, -2.125f, 1};
        CHECK(near(YawOf(scene), std::atan2(0.790f, -0.602f)));
        // viewer 0.4 m back, 0.45 m up, scale 0.1: camera 4 units back, 4.5 up from the anchor
        TableCamera(cam, {10, 0, 20}, 0.0f, 0.1f, {0, 0.45f, -0.4f}, 0.0f, std::atan2(0.45f, 0.4f));
        CHECK(near(cam[12], 10) && near(cam[13], 4.5f) && near(cam[14], 16));
        // ...and it looks at the anchor: forward is parallel to (anchor - camera)
        CHECK(near(cam[8], 0) && near(cam[9] / cam[10], -4.5f / 4.0f));
        // table turned 90 degrees: "back" is now -X
        TableCamera(cam, {0, 0, 0}, 1.5707963f, 0.1f, {0, 0, -0.4f}, 0.0f, 0.0f);
        CHECK(near(cam[12], -4) && near(cam[14], 0) && near(cam[8], 1));
        // follow: first call snaps; inside the dead zone nothing moves; far jumps snap
        Vec3 a;
        bool valid = false;
        CHECK(Follow(a, valid, {1, 0, 1}, 0.016f, 0.5f, 0.2f, 5.0f) && valid && near(a.x, 1));
        CHECK(!Follow(a, valid, {1.1f, 0, 1}, 0.016f, 0.5f, 0.2f, 5.0f) && near(a.x, 1));
        for (int i = 0; i < 300; ++i) Follow(a, valid, {3, 0, 1}, 0.016f, 0.5f, 0.2f, 5.0f);
        CHECK(near(a.x, 2.8f) && near(a.z, 1));  // settles at the dead-zone edge
        CHECK(!Follow(a, valid, {3, 0, 1}, 0.016f, 0.0f, 0.0f, 5.0f) && near(a.x, 2.8f));  // speed 0: frozen
        CHECK(Follow(a, valid, {50, 0, 1}, 0.016f, 0.5f, 0.2f, 5.0f) && near(a.x, 50));
        // stick: table and game facing the same way -> unchanged
        float ox, oy;
        RotateStick(0.3f, 1.0f, 0.5f, 0.5f, ox, oy);
        CHECK(near(ox, 0.3f) && near(oy, 1.0f));
        // game camera turned 90 deg from the table: "forward on the table" is the game's "left"
        RotateStick(0.0f, 1.0f, 0.0f, 1.5707963f, ox, oy);
        float g[16];
        CameraWorld(g, 1.5707963f, 0.0f, {});
        // world direction the game will walk = ox*right + oy*forward of the game camera
        const float wx = ox * g[0] + oy * g[8], wz = ox * g[2] + oy * g[10];
        CHECK(near(wx, 0) && near(wz, 1));  // table forward (yaw 0) = +Z
    }
    // headset pose -> game eye camera (Stage 2)
    {
        using namespace lhpvr::table;
        auto close = [](float a, float b) { return std::fabs(a - b) < 1e-3f; };
        float ax[9];
        XrQuatToLhAxes(0, 0, 0, 1, ax);  // identity: looking -z in OpenXR = +z in the game
        CHECK(close(ax[0], 1) && close(ax[4], 1) && close(ax[8], 1) && close(ax[6], 0));
        const float s = 0.70710678f;
        XrQuatToLhAxes(0, s, 0, s, ax);  // turned 90 deg left in OpenXR (+Y rotation)
        CHECK(close(ax[6], -1) && close(ax[8], 0));            // looks toward -x (left)
        CHECK(close(ax[0], 0) && close(ax[2], 1));             // right axis now points away (+z)
        const Vec3 p = XrToLh(0.1f, 1.2f, -0.3f);
        CHECK(close(p.x, 0.1f) && close(p.y, 1.2f) && close(p.z, 0.3f));
        // table placed in front of / below a head looking straight ahead
        XrQuatToLhAxes(0, 0, 0, 1, ax);
        const RoomTable t = PlaceTable({0, 1.15f, 0}, ax, 0.40f, 0.45f);
        CHECK(close(t.yaw, 0) && close(t.center.y, 0.70f) && close(t.center.z, 0.40f));
        // that same head, seen through EyeCamera, is the flat preview camera position
        float cam[16];
        EyeCamera(cam, {10, 0, 20}, 0.0f, 0.1f, t, {0, 1.15f, 0}, ax);
        CHECK(close(cam[12], 10) && close(cam[13], 4.5f) && close(cam[14], 16.0f) && close(cam[10], 1) && close(cam[15], 1));
        // table heading 90 deg in the game: the eye sits 4 units "behind" along -x
        EyeCamera(cam, {0, 0, 0}, 1.5707963f, 0.1f, t, {0, 1.15f, 0}, ax);
        CHECK(close(cam[12], -4.0f) && close(cam[14], 0) && close(cam[8], 1));
        // lens from a symmetric 100 x 90 degree view
        float fovV = 0, hw = 0;
        CHECK(LensFromFov(-0.8727f, 0.8727f, 0.7854f, -0.7854f, fovV, hw));
        CHECK(close(fovV, 1.5708f) && close(hw, std::tan(0.7854f) / std::tan(0.8727f)));
        CHECK(!LensFromFov(0, 0, 0, 0, fovV, hw));
    }

    {   // Stage 3: VR controllers -> virtual gamepad
        using namespace lhpvr::vr_gamepad;
        const auto close = [](float x, float y) { return std::fabs(x - y) < 1e-3f; };
        FearVrInputState s{};
        s.moveX = 1.0f; s.moveY = -0.5f; s.turnX = -1.0f;
        s.buttons = FEARVR_IB_RIGHT_PRIMARY | FEARVR_IB_LEFT_SECONDARY | FEARVR_IB_LEFT_MENU;
        s.trigger[FEARVR_HAND_RIGHT] = 1.0f;
        s.squeeze[FEARVR_HAND_LEFT] = 0.9f;
        XINPUT_GAMEPAD p = Map(s, false);  // right-handed: as a gamepad
        CHECK(p.sThumbLX == 32767 && p.sThumbLY == -16384 && p.sThumbRX == -32767);
        CHECK(p.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_LEFT_SHOULDER));
        CHECK(p.bRightTrigger == 255 && p.bLeftTrigger == 0);
        p = Map(s, true);  // left-handed: every binding mirrored
        CHECK(p.sThumbLX == -32767 && p.sThumbRX == 32767 && p.sThumbRY == -16384);
        CHECK(p.wButtons == (XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_RIGHT_SHOULDER));
        CHECK(p.bLeftTrigger == 255 && p.bRightTrigger == 0);
        XINPUT_GAMEPAD a{}, b{};
        a.wButtons = XINPUT_GAMEPAD_A; a.sThumbLX = 1000;
        b.wButtons = XINPUT_GAMEPAD_B; b.sThumbLX = -20000; b.bLeftTrigger = 9;
        const XINPUT_GAMEPAD m = Merge(a, b);
        CHECK(m.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B) && m.sThumbLX == -20000 && m.bLeftTrigger == 9);
        float amp = 0;
        CHECK(RumbleHands(65535, 0, true, amp) == FEARVR_HAND_MASK_RIGHT && close(amp, 1.0f));
        CHECK(RumbleHands(0, 32768, false, amp) == FEARVR_HAND_MASK_RIGHT && amp > 0.49f && amp < 0.51f);
        CHECK(RumbleHands(0, 0, false, amp) == 0);
        // menu mode (input.menu_either_hand): off-hand face buttons act as A/B, either stick navigates
        p = Map(s, true, true);
        CHECK(p.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_RIGHT_SHOULDER));
        CHECK(p.sThumbLX == 32767 && p.sThumbLY == -16384 && p.sThumbRX == 0 && p.sThumbRY == 0);
        FearVrInputState t{};
        t.buttons = FEARVR_IB_LEFT_PRIMARY;  // the left (dominant) lower button stays A
        CHECK(Map(t, true, true).wButtons == XINPUT_GAMEPAD_A && Map(t, true, false).wButtons == XINPUT_GAMEPAD_A);
        // Steam Frame controllers: labelled buttons, View = Back, Menu = Start
        FearVrInputState f{};
        f.flags = FEARVR_IF_VALID | FEARVR_IF_FOCUSED | FEARVR_IF_FRAME_PROFILE;
        f.moveX = 1.0f; f.turnY = 1.0f;
        f.buttons = FEARVR_IB_RIGHT_PRIMARY | FEARVR_IB_RIGHT_Y | FEARVR_IB_RIGHT_MENU | FEARVR_IB_LEFT_VIEW |
                    FEARVR_IB_LEFT_DPAD_DOWN | FEARVR_IB_LEFT_BUMPER;
        f.trigger[FEARVR_HAND_LEFT] = 1.0f;
        p = Map(f, false, true);  // right-handed: an Xbox pad
        CHECK(p.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK |
                             XINPUT_GAMEPAD_DPAD_DOWN | XINPUT_GAMEPAD_LEFT_SHOULDER));
        CHECK(p.sThumbLX == 32767 && p.sThumbRY == 32767 && p.bLeftTrigger == 255 && p.bRightTrigger == 0);
        p = Map(f, true, true);  // left-handed: sides swap, d-pad down = A, labels unchanged
        CHECK(p.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_START | XINPUT_GAMEPAD_BACK |
                             XINPUT_GAMEPAD_RIGHT_SHOULDER));
        CHECK(p.sThumbLY == 32767 && p.sThumbRX == 32767 && p.bRightTrigger == 255 && p.bLeftTrigger == 0);
        p = Map(f, true, true, true);  // input.left_stick_walks: left-handed, but the left stick still walks
        CHECK(p.sThumbLX == 32767 && p.sThumbRY == 32767 && p.bRightTrigger == 255);
        FearVrInputState g = f;
        g.flags = FEARVR_IF_VALID | FEARVR_IF_FOCUSED;  // generic controllers too
        g.buttons = 0;
        p = Map(g, true, false, true);
        CHECK(p.sThumbLX == 32767 && p.sThumbRY == 32767);
        f.buttons = FEARVR_IB_LEFT_DPAD_LEFT | FEARVR_IB_LEFT_DPAD_UP | FEARVR_IB_LEFT_DPAD_RIGHT;
        CHECK(Map(f, true).wButtons == (XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_Y | XINPUT_GAMEPAD_B));
    }

    {   // play.outside_view_fade: eye -> game camera rotation
        using namespace lhpvr::table;
        float a[16], b[16], q[4];
        CameraWorld(a, 0.7f, 0.3f, {1, 2, 3});
        CameraWorld(b, -0.4f, 0.5f, {0, 0, 0});
        RelativeQuat(a, b, q);
        const Vec3 tests[] = {{0, 0, 1}, {1, 0, 0}, {0.3f, -0.6f, 0.8f}};
        for (const Vec3& v : tests) {
            const Vec3 w = Add(Add(Mul({a[0], a[1], a[2]}, v.x), Mul({a[4], a[5], a[6]}, v.y)), Mul({a[8], a[9], a[10]}, v.z));
            const Vec3 want{w.x * b[0] + w.y * b[1] + w.z * b[2], w.x * b[4] + w.y * b[5] + w.z * b[6],
                            w.x * b[8] + w.y * b[9] + w.z * b[10]};
            const Vec3 got = RotateByQuat(q, v);
            CHECK(std::fabs(got.x - want.x) < 1e-4f && std::fabs(got.y - want.y) < 1e-4f && std::fabs(got.z - want.z) < 1e-4f);
        }
        RelativeQuat(a, a, q);  // same camera: no turn
        CHECK(std::fabs(q[3]) > 0.9999f);
    }

    {   // shader pair precompile: learn vertex->pixel line swaps, predict the pixel source
        using namespace lhpvr::shader_pairs;
        Rules r;
        const std::string vs1 = "uniform float4 reserve[251] : c0;\r\nbody A\nshared VS decl\nend";
        const std::string ps1 = "uniform float4 reserve[72] : c0;\r\nbody A\nshared PS decl\nend";
        CHECK(Learn(vs1, ps1, r) == 2);
        CHECK(Learn(vs1, ps1, r) == 0);
        CHECK(Learn("a\nb", "a", r) == -1);                    // line counts differ: nothing learned
        const std::string vs2 = "uniform float4 reserve[251] : c0;\r\nbody B\nshared VS decl\nend";
        std::string ps;
        CHECK(Predict(vs2, r, ps) && ps == "uniform float4 reserve[72] : c0;\r\nbody B\nshared PS decl\nend");
        CHECK(!Predict("nothing to swap\n", r, ps) && ps == "nothing to swap\n");
    }

    {   // Stage 4: saving settings into lhpvr.ini
        using lhpvr::Config;
        const std::string ini = "# c\r\ntable.world_scale = 0.1\r\n  table.turn_deg=5\r\ntable.turn_deg_x = 1\r\n";
        std::string t = Config::SetInIniText(ini, "table.world_scale", "0.2000");
        CHECK(t == "# c\r\ntable.world_scale = 0.2000\r\n  table.turn_deg=5\r\ntable.turn_deg_x = 1\r\n");
        t = Config::SetInIniText(t, "table.turn_deg", "-12.5");
        CHECK(t.find("table.turn_deg = -12.5\r\n") != std::string::npos && t.find("turn_deg_x = 1") != std::string::npos);
        t = Config::SetInIniText("a = 1", "table.height_offset_m", "0.050");
        CHECK(t == "a = 1\ntable.height_offset_m = 0.050\n");
    }

    {   // game settings file (pcconfig.txt): depth of field off, vibration on, player's values restorable
        using namespace lhpvr::pcconfig;
        const std::string orig = "FileVersion                 3\r\nVibration                   0\r\nDoFEnabled                  1\r\nDoFEnabledX 7\r\n";
        std::string t = orig, v;
        CHECK(Get(t, "DoFEnabled", v) && v == "1");
        CHECK(!Get(t, "DoF", v));
        std::map<std::string, std::string> keep;
        auto ch = Apply(t, {{"DoFEnabled", "0", true}, {"Vibration", "1", true}, {"Missing", "1", true}}, keep);
        CHECK(ch.size() == 2 && keep.size() == 2 && keep["DoFEnabled"] == "1" && keep["Vibration"] == "0");
        CHECK(t.find("DoFEnabled                  0\r\n") != std::string::npos && Get(t, "DoFEnabledX", v) && v == "7");
        CHECK(Apply(t, {{"DoFEnabled", "0", true}}, keep).empty() && keep["DoFEnabled"] == "1");  // second launch: no-op
        keep = ParseOriginals(FormatOriginals(keep));
        ch = Apply(t, {{"DoFEnabled", "0", false}, {"Vibration", "1", false}}, keep);  // flags off: restore
        CHECK(ch.size() == 2 && keep.empty() && t == orig);
    }

    {   // Stage 4: view alignment to the game camera (table.align_to_game_camera)
        using namespace lhpvr::view_align;
        const float dt = 1.0f / 144.0f;
        const float a = 90.0f * kDeg;
        CHECK(IsCutscenePattern(14, 7) && IsCutscenePattern(12, 7));
        CHECK(!IsCutscenePattern(17, 7) && !IsCutscenePattern(16, 7) && !IsCutscenePattern(16, 10));  // pause, menu, loading
        CHECK(!IsCutscenePattern(22, 14) && !IsCutscenePattern(28, 22) && !IsCutscenePattern(0, 0));     // gameplay, none
        {   // loading cauldron: 12 / 7 straight after 10 / 5, until anything else shows
            CauldronTracker c;
            CHECK(!c.Update(14, 7) && !c.Update(12, 7));                       // cutscene / menu fade
            CHECK(!c.Update(10, 5) && c.Update(12, 7) && c.Update(0, 0) == false && c.Update(12, 7));
            CHECK(!c.Update(17, 10) && !c.Update(12, 7));                      // loaded
            CHECK(!c.Update(10, 5) && !c.Update(14, 7) && !c.Update(12, 7));   // story cutscene after loading
        }
        {
            IntroTracker t;
            CHECK(!t.Update(0, 0) && t.Update(11, 5) && t.Update(10, 5) && t.Update(11, 5));  // logos, intro scene
            CHECK(!t.Update(16, 7) && !t.Update(10, 5) && !t.Update(11, 5));                  // main menu: later loading screens don't count
            IntroTracker s2;
            CHECK(s2.Update(10, 5) && !s2.Update(12, 7) && !s2.Update(10, 5));                // skipped into the cauldron
        }
        CHECK(std::fabs(AngleDiff(170.0f * kDeg, -170.0f * kDeg) - (-20.0f * kDeg)) < 1e-4f);
        State s;
        CHECK(Update(s, 0.0f, {0, 0, 0}, false, false, 0.0f, dt) == Reason::None);  // first frame: init
        // gameplay: the game camera swings around, the table stays put
        int snaps = 0;
        for (int i = 0; i < 400; ++i)
            snaps += Update(s, a * i / 400.0f, {0, 0, 0}, false, false, 0.0f, dt) != Reason::None;
        CHECK(snaps == 0);
        // new area: waits until the camera is still for 0.25 s, then one step
        Reason r = Update(s, a, {50, 0, 0}, false, true, 0.0f, dt);
        CHECK(r == Reason::None);
        int frames = 0;
        while ((r = Update(s, a, {50, 0, 0}, false, false, 0.0f, dt)) == Reason::None && frames < 1000) ++frames;
        CHECK(r == Reason::NewArea && frames >= 30 && frames <= 40);
        // cutscene starts; the camera keeps moving: aligned anyway after 1.5 s
        State c;
        Update(c, 0.0f, {0, 0, 0}, false, false, 0.0f, dt);
        frames = 0;
        r = Reason::None;
        while (r == Reason::None && frames < 1000) {
            r = Update(c, a + 0.001f * frames, {0, 0, 0.1f * frames}, true, false, 0.0f, dt);
            ++frames;
        }
        CHECK(r == Reason::ControlTaken && frames >= 210 && frames <= 220);
        // camera cut inside the cutscene
        for (int i = 0; i < 100; ++i) Update(c, a, {0, 0, 0}, true, false, a, dt);
        r = Update(c, -a, {30, 0, 0}, true, false, a, dt);
        frames = 0;
        while (r == Reason::None && frames < 1000) r = Update(c, -a, {30, 0, 0}, true, false, a, dt), ++frames;
        CHECK(r == Reason::CameraCut);
        // slow pan in a cutscene: nothing until it is 35 degrees away, then after it settles
        State p;
        Update(p, 0.0f, {0, 0, 0}, true, false, 0.0f, dt);
        int panSnaps = 0;
        float yaw = 0.0f;
        for (int i = 0; i < 144; ++i) {  // 30 degrees in 1 s
            yaw += 30.0f * kDeg / 144.0f;
            panSnaps += Update(p, yaw, {0, 0, 0}, true, false, 0.0f, dt) != Reason::None;
        }
        CHECK(panSnaps == 0);
        for (int i = 0; i < 48; ++i) yaw += 0.2f * kDeg, Update(p, yaw, {0, 0, 0}, true, false, 0.0f, dt);
        r = Reason::None;
        for (int i = 0; i < 100 && r == Reason::None; ++i) r = Update(p, yaw, {0, 0, 0}, true, false, 0.0f, dt);
        CHECK(r == Reason::Drift);
        // control back to the player, camera already matches: no needless step
        r = Reason::None;
        for (int i = 0; i < 200 && r == Reason::None; ++i) r = Update(p, yaw, {0, 0, 0}, false, false, yaw, dt);
        CHECK(r == Reason::None);
    }

    std::printf("unit_tests: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
