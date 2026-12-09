// Unit checks for pure logic: config parsing/validation and hashing.
// Run: build\bin\Release\unit_tests.exe  (exit code 0 = all passed)
#include <cstdio>
#include <string>
#include <vector>

#include "core/config.h"
#include "core/version_check.h"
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

    std::printf("unit_tests: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
