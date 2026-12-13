#include <windows.h>
#include <cstdio>
#include "core/game_settings.h"

#include <string>
#include <vector>

#include "core/config.h"
#include "core/pcconfig.h"
#include "diagnostics/log.h"
#include "schema_gen.h"

namespace lhpvr::game_settings {
namespace {

std::vector<std::string> g_lines;  // what happened, logged later by LogResult

bool ReadAll(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart < (1 << 20);
    if (ok) {
        out.resize(static_cast<size_t>(size.QuadPart));
        DWORD got = 0;
        ok = out.empty() || (ReadFile(h, out.data(), static_cast<DWORD>(out.size()), &got, nullptr) &&
                             got == out.size());
    }
    CloseHandle(h);
    return ok;
}

bool WriteAll(const std::wstring& path, const std::string& text) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD put = 0;
    const bool ok = text.empty() || (WriteFile(h, text.data(), static_cast<DWORD>(text.size()), &put, nullptr) &&
                                     put == text.size());
    CloseHandle(h);
    return ok;
}

bool Exists(const std::wstring& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

// %APPDATA%\WB Games\LEGO* Harry Potter*\pcconfig.txt (the folder name has (R)/(TM) signs)
std::wstring FindPcConfig() {
    wchar_t appdata[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"APPDATA", appdata, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return {};
    const std::wstring base = std::wstring(appdata) + L"\\WB Games\\";
    WIN32_FIND_DATAW fd{};
    HANDLE f = FindFirstFileW((base + L"LEGO*Harry Potter*").c_str(), &fd);
    if (f == INVALID_HANDLE_VALUE) return {};
    std::wstring found;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            const std::wstring p = base + fd.cFileName + L"\\pcconfig.txt";
            if (Exists(p)) {
                found = p;
                break;
            }
        }
    } while (FindNextFileW(f, &fd));
    FindClose(f);
    return found;
}

}  // namespace

void ApplyEarly(HMODULE self) {
    wchar_t buf[MAX_PATH * 2];
    const DWORD len = GetModuleFileNameW(self, buf, MAX_PATH * 2);
    std::wstring dir(buf, len);
    dir = dir.substr(0, dir.find_last_of(L"\\/"));

    // Only inside the game itself (test programs load this DLL too).
    const DWORD exeLen = GetModuleFileNameW(nullptr, buf, MAX_PATH * 2);
    const std::wstring exe(buf, exeLen);
    const std::wstring exeName = exe.substr(exe.find_last_of(L"\\/") + 1);
    if (lstrcmpiW(exeName.c_str(), L"LEGOHarryPotter.exe") != 0) {
        g_lines.push_back("game settings: not the game exe - pcconfig.txt left alone");
        return;
    }

    constexpr size_t kCount = sizeof(kSchema) / sizeof(kSchema[0]);
    std::string iniText;
    std::vector<std::string> warnings;
    const Config cfg = ReadAll(dir + L"\\lhpvr.ini", iniText) ? Config::Parse(iniText, kSchema, kCount, warnings)
                                                              : Config::Defaults(kSchema, kCount);
    // Mod off or safe mode: every flag counts as off, so the player's values go back.
    const bool modOn = cfg.GetBool("features.vr_enabled") && !Exists(dir + L"\\lhpvr_safe_mode") &&
                       !Exists(dir + L"\\lhpvr_safe_mode.txt");

    const std::wstring path = FindPcConfig();
    if (path.empty()) {
        g_lines.push_back("game settings: pcconfig.txt not found (game not run yet?) - nothing changed");
        return;
    }
    std::string text;
    if (!ReadAll(path, text)) {
        g_lines.push_back("game settings: could not read pcconfig.txt - nothing changed");
        return;
    }
    const std::wstring origPath = dir + L"\\lhpvr-game-settings.txt";
    std::string origText;
    ReadAll(origPath, origText);
    auto originals = pcconfig::ParseOriginals(origText);
    const auto originalsBefore = originals;

    // vr.render_resolution: the game's picture size (each headset eye is 2216x2216;
    // the game's own 1920x1080 is stretched ~2x in height). 16:9 keeps menus right.
    const std::string& res = cfg.GetString("vr.render_resolution");
    const char* w = res == "1440p" ? "2560" : res == "4k" ? "3840" : res == "5k" ? "5120" : "";
    const char* h = res == "1440p" ? "1440" : res == "4k" ? "2160" : res == "5k" ? "2880" : "";
    // "steamvr" (default): SteamVR's recommended eye height x vr.supersampling,
    // 16:9 wide. The headset program writes the recommendation to
    // lhpvr-eye-size.txt each run; the first run ever uses 2216 (Steam Frame).
    char sw[16] = {}, sh[16] = {};
    if (res == "steamvr") {
        unsigned rw = 0, rh = 0;
        FILE* f = nullptr;
        if (_wfopen_s(&f, (dir + L"\\lhpvr-eye-size.txt").c_str(), L"r") == 0 && f) {
            if (fscanf_s(f, "recommended %u %u", &rw, &rh) != 2) rh = 0;
            fclose(f);
        }
        if (rh < 256 || rh > 8192) rh = 2216;
        const double ss = cfg.GetFloat("vr.supersampling");
        unsigned gh = static_cast<unsigned>(rh * ss + 0.5);
        if (gh < 540) gh = 540;
        if (gh > 4320) gh = 4320;  // 8K-wide 16:9 is the most a D3D9 back buffer may be here
        // Full screen only takes sizes the monitor lists (the game falls back
        // to its old size otherwise, seen 2026-12-13: 3936x2216 -> 3840x2160),
        // so snap to the nearest 16:9 size Windows reports for this monitor.
        unsigned gw = (gh * 16 / 9) & ~7u;
        {
            const unsigned want = gh;
            unsigned bestH = 0;
            DEVMODEW dm{};
            dm.dmSize = sizeof(dm);
            for (DWORD i = 0; EnumDisplaySettingsW(nullptr, i, &dm); ++i) {
                const unsigned mw = dm.dmPelsWidth, mh = dm.dmPelsHeight;
                if (mw * 9 != mh * 16) continue;
                const unsigned d = mh > want ? mh - want : want - mh;
                const unsigned bd = bestH > want ? bestH - want : want - bestH;
                if (bestH == 0 || d < bd || (d == bd && mh > bestH)) bestH = mh;
            }
            if (bestH) gh = bestH, gw = bestH * 16 / 9;
        }
        snprintf(sw, sizeof(sw), "%u", gw);
        snprintf(sh, sizeof(sh), "%u", gh);
        w = sw, h = sh;
        g_lines.push_back("game settings: picture size from SteamVR: " + std::to_string(rh) + " recommended x " +
                          std::to_string(ss).substr(0, 4) + " supersampling -> nearest screen size " + sw + "x" + sh);
    }
    const bool resOn = modOn && *w;
    const std::vector<pcconfig::Override> overrides = {
        {"ScreenWidth", resOn ? w : "1920", resOn},
        {"ScreenHeight", resOn ? h : "1080", resOn},
        {"EdgeAAEnabled", "1", modOn && cfg.GetBool("render.edge_aa")},
        {"DoFEnabled", "0", modOn && cfg.GetBool("render.no_depth_of_field")},
        {"Vibration", "1", modOn && cfg.GetBool("input.game_vibration")},
        {"MotionBlurEnabled", "0", modOn && cfg.GetBool("render.no_motion_blur")},
    };
    const auto changes = pcconfig::Apply(text, overrides, originals);
    if (changes.empty()) {
        if (originals != originalsBefore) WriteAll(origPath, pcconfig::FormatOriginals(originals));
        g_lines.push_back("game settings: pcconfig.txt already as wanted");
        return;
    }
    const std::wstring backup = path + L".lhpvr-backup";
    if (!Exists(backup)) CopyFileW(path.c_str(), backup.c_str(), TRUE);  // first change ever: keep the untouched file
    if (!WriteAll(path, text)) {
        g_lines.push_back("game settings: could not write pcconfig.txt - nothing changed");
        return;
    }
    WriteAll(origPath, pcconfig::FormatOriginals(originals));
    for (const auto& c : changes) g_lines.push_back("game settings: " + c);
}

void LogResult() {
    for (const auto& l : g_lines) LOG_I("%s", l.c_str());
}

}  // namespace lhpvr::game_settings
