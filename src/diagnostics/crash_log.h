#pragma once
// diagnostics.crash_log: on a crash, log the exception, registers and a rough
// call stack, and write a minidump to lhpvr-logs\ (then Windows carries on).
namespace lhpvr::crash_log {
void Install();  // at start, and again once the device exists (in case the game set its own filter)
}  // namespace lhpvr::crash_log
