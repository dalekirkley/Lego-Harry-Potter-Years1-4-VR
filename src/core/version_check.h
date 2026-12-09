#pragma once
#include <string>

namespace lhpvr {

// SHA-256 of a file as uppercase hex, or empty on failure.
std::string Sha256File(const std::wstring& path);
// SHA-256 of a buffer as uppercase hex.
std::string Sha256Bytes(const void* data, size_t size);

struct KnownBuild {
    const char* sha256;
    const char* name;
};

// Game builds the mod's hooks were made for. Add a line when a new build is verified.
inline constexpr KnownBuild kKnownBuilds[] = {
    {"6EE3DC4C3062972545F9FF4C3F6707E5D493A42E8E15FAF1452ABBE509854B00",
     "LEGO Harry Potter Years 1-4, Steam app 21130 buildid 660 (exe 1.0.0.0)"},
};

const KnownBuild* FindKnownBuild(const std::string& sha256);

}  // namespace lhpvr
