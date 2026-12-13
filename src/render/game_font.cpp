// play.return_to_area message in the game's own font (D-026, user: "use the
// game font"). The game loads its menu font as a 512x512 DXT5 texture
// (found with dev.texture_dump: texture #5 of the boot, DXT5-compressed). When the game fills a
// texture with exactly those pixels (CRC-32 below), the message is built from
// the letters in it and saved next to the game as lhpvr-message.bmp, which the
// headset host shows. Nothing of the game's is shipped with the mod: the
// picture is made on the player's own PC from the player's own copy, every run.
//
// The letter boxes are where each letter sits in that texture (pixels, plus the
// line each sits on). A different game build or language would give another
// CRC: then nothing is written and the host keeps its stand-in font.
#include "render/game_font.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "core/entry.h"
#include "diagnostics/log.h"
#include "diagnostics/frame_grab.h"

namespace lhpvr::game_font {
namespace {

constexpr uint32_t kFontCrc = 0x1A5DAC5Au;
constexpr int kTex = 512;

struct Letter {
    char c;
    int x0, y0, x1, y1;  // box in the texture
    int baseline;        // y of the line the letter stands on
};
const Letter kLetters[] = {
    {'A', 2, 343, 35, 377, 377},     {'P', 162, 389, 190, 424, 425}, {'R', 232, 390, 263, 427, 425},
    {'T', 292, 387, 319, 425, 425},  {'a', 109, 448, 131, 473, 473}, {'e', 215, 447, 233, 472, 473},
    {'l', 398, 437, 414, 473, 473},  {'n', 457, 447, 484, 474, 473}, {'o', 488, 447, 509, 472, 473},
    {'r', 115, 206, 136, 232, 232},  {'t', 162, 198, 182, 234, 232}, {'u', 187, 205, 211, 233, 232},
    {'v', 215, 205, 240, 231, 232},  {'y', 309, 202, 335, 238, 232},
};
constexpr const char* kMessage = "Return To Play Area";
constexpr int kOutW = 512, kOutH = 64, kAscent = 42, kGap = 3, kSpace = 14, kOutline = 1;

std::atomic<bool> g_done{false};

// DXT5: 4x4 pixel blocks of 16 bytes, 128 blocks per row of blocks; the
// first 8 bytes of a block are its alpha (two ends + 3-bit index per pixel).
uint8_t AlphaAt(const uint8_t* rows, int pitch, int x, int y) {
    const uint8_t* b = rows + static_cast<size_t>(y / 4) * pitch + (x / 4) * 16;
    const int a0 = b[0], a1 = b[1];
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i) bits |= static_cast<uint64_t>(b[2 + i]) << (8 * i);
    const int idx = static_cast<int>((bits >> (3 * ((y % 4) * 4 + (x % 4)))) & 7);
    if (idx == 0) return static_cast<uint8_t>(a0);
    if (idx == 1) return static_cast<uint8_t>(a1);
    if (a0 > a1) return static_cast<uint8_t>(((8 - idx) * a0 + (idx - 1) * a1) / 7);
    if (idx == 6) return 0;
    if (idx == 7) return 255;
    return static_cast<uint8_t>(((6 - idx) * a0 + (idx - 1) * a1) / 5);
}

// DXT5 colour (bytes 8-15 of a block: two RGB565 ends + 2-bit index per
// pixel), as brightness 0..255. The font is white letters with a dark border
// baked in: alpha covers both, brightness tells the letter from the border.
uint8_t BrightAt(const uint8_t* rows, int pitch, int x, int y) {
    const uint8_t* b = rows + static_cast<size_t>(y / 4) * pitch + (x / 4) * 16 + 8;
    const int c0 = b[0] | (b[1] << 8), c1 = b[2] | (b[3] << 8);
    const auto lum = [](int c) { return (((c >> 11) & 31) * 255 / 31 * 3 + ((c >> 5) & 63) * 255 / 63 * 6 + (c & 31) * 255 / 31) / 10; };
    const int l0 = lum(c0), l1 = lum(c1);
    const uint32_t bits = b[4] | (b[5] << 8) | (b[6] << 16) | (static_cast<uint32_t>(b[7]) << 24);
    const int idx = (bits >> (2 * ((y % 4) * 4 + (x % 4)))) & 3;
    const int l = idx == 0 ? l0 : idx == 1 ? l1 : idx == 2 ? (2 * l0 + l1) / 3 : (l0 + 2 * l1) / 3;
    return static_cast<uint8_t>(l);
}

uint32_t Crc32(const uint8_t* rows, int pitch) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        init = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (int y = 0; y < kTex / 4; ++y) {  // rows of DXT5 blocks
        const uint8_t* p = rows + static_cast<size_t>(y) * pitch;
        for (int i = 0; i < (kTex / 4) * 16; ++i) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

const Letter* Find(char c) {
    for (const auto& l : kLetters)
        if (l.c == c) return &l;
    return nullptr;
}

void Build(const uint8_t* rows, int pitch) {
    // letters' alpha onto a line, centred
    int width = 0;
    for (const char* p = kMessage; *p; ++p) {
        const Letter* l = Find(*p);
        width += l ? (l->x1 - l->x0 + kGap) : kSpace;
    }
    std::vector<uint8_t> fill(kOutW * kOutH, 0), border(kOutW * kOutH, 0);
    int x = (kOutW - width) / 2;
    for (const char* p = kMessage; *p; ++p) {
        const Letter* l = Find(*p);
        if (!l) {
            x += kSpace;
            continue;
        }
        const int top = kAscent - (l->baseline - l->y0);
        for (int y = l->y0; y < l->y1; ++y)
            for (int xx = l->x0; xx < l->x1; ++xx) {
                const int ox = x + (xx - l->x0), oy = top + (y - l->y0);
                if (ox < 0 || ox >= kOutW || oy < 0 || oy >= kOutH) continue;
                const int a = AlphaAt(rows, pitch, xx, y);
                const int letter = a * BrightAt(rows, pitch, xx, y) / 255;
                if (a > border[oy * kOutW + ox]) border[oy * kOutW + ox] = static_cast<uint8_t>(a);
                if (letter > fill[oy * kOutW + ox]) fill[oy * kOutW + ox] = static_cast<uint8_t>(letter);
            }
        x += l->x1 - l->x0 + kGap;
    }
    // host format (patch 0004): r = letters, g = dark outline around them
    std::vector<uint8_t> px(kOutW * kOutH * 4);
    for (int y = 0; y < kOutH; ++y)
        for (int xx = 0; xx < kOutW; ++xx) {
            uint8_t best = 0;
            for (int dy = -kOutline; dy <= kOutline; ++dy)
                for (int dx = -kOutline; dx <= kOutline; ++dx) {
                    const int sx = xx + dx, sy = y + dy;
                    if (sx < 0 || sx >= kOutW || sy < 0 || sy >= kOutH || dx * dx + dy * dy > kOutline * kOutline) continue;
                    if (border[sy * kOutW + sx] > best) best = border[sy * kOutW + sx];
                }
            uint8_t* o = &px[(y * kOutW + xx) * 4];  // BMP byte order B, G, R, A
            o[0] = 0;
            o[1] = best;
            o[2] = fill[y * kOutW + xx];
            o[3] = 255;
        }
    const std::wstring path = entry::ModDir() + L"\\lhpvr-message.bmp";
    const bool ok = frame_grab::WriteBmp(path.c_str(), px.data(), kOutW, kOutH, kOutW * 4);
    LOG_I("game_font: found the game's menu font - \"%s\" written in it to lhpvr-message.bmp%s", kMessage,
          ok ? "" : " - FAILED to write");
}

}  // namespace

void OnTextureFilled(unsigned width, unsigned height, bool dxt5, const void* bits, int pitch) {
    if (g_done.load() || width != kTex || height != kTex || !dxt5 || !bits) return;
    const auto* rows = static_cast<const uint8_t*>(bits);
    __try {
        if (Crc32(rows, pitch) != kFontCrc) return;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (g_done.exchange(true)) return;
    Build(rows, pitch);
}

}  // namespace lhpvr::game_font
