#pragma once
#include <string>

namespace lhpvr::log {

enum class Level { Error = 0, Warn = 1, Info = 2, Debug = 3 };

void Open(const std::wstring& path);       // truncates; safe to call once
void SetLevel(Level level);
Level ParseLevel(const std::string& name);  // "error|warn|info|debug"
void Write(Level level, const char* fmt, ...);

}  // namespace lhpvr::log

#define LOG_E(...) ::lhpvr::log::Write(::lhpvr::log::Level::Error, __VA_ARGS__)
#define LOG_W(...) ::lhpvr::log::Write(::lhpvr::log::Level::Warn, __VA_ARGS__)
#define LOG_I(...) ::lhpvr::log::Write(::lhpvr::log::Level::Info, __VA_ARGS__)
#define LOG_D(...) ::lhpvr::log::Write(::lhpvr::log::Level::Debug, __VA_ARGS__)
