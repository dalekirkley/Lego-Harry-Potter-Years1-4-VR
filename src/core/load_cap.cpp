// perf.no_loading_cap (BUG-008 stutter): the game's frame limiter at
// 0x966E70 (build 660), called once a frame on the drawing thread, sleeps
// out the rest of a 1/60 s frame (at least 1 ms) whenever its loading thread
// is busy ([0x101B5E0]+0x28 != +0x2C) or [0x1042BEC] is set - there to leave
// CPU time for loading on 2010 PCs. In VR the game draws one picture per eye,
// 144 a second, so the cap halved the headset's rate for about a second
// after every loading screen and cutscene, and while walking into areas that
// stream in. Measured in the test game (fake headset, SS 1.5): eye pictures
// 16-17 ms (budget 6.9), of which 11-16 ms asleep here. With the flag the
// limiter returns at once; the loading thread has its own CPU core.
// The flag is read live (it can be switched while playing).
#include "core/load_cap.h"

#include <windows.h>

#include <cstring>

#include "MinHook.h"
#include "core/config.h"
#include "diagnostics/log.h"

namespace lhpvr::load_cap {
namespace {
constexpr uintptr_t kLimiter = 0x966E70;
// sub esp,10h / cmp [1042BECh],0 / jne +19h / mov eax,[101B5E0h]
const unsigned char kSig[] = {0x83, 0xEC, 0x10, 0x83, 0x3D, 0xEC, 0x2B, 0x04, 0x01, 0x00,
                              0x75, 0x19, 0xA1, 0xE0, 0xB5, 0x01, 0x01};
using Limiter_t = int(__cdecl*)();
Limiter_t g_real = nullptr;
long g_skipped = 0;

int __cdecl HookLimiter() {
    if (live_config::Get()->GetBool("perf.no_loading_cap")) {
        ++g_skipped;
        return 0;  // the original also returns 0; its own timestamp is only read by itself
    }
    return g_real();
}
}  // namespace

void Install() {
    const void* p = reinterpret_cast<const void*>(kLimiter);
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(p, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT || std::memcmp(p, kSig, sizeof(kSig)) != 0) {
        LOG_W("load_cap: skipped - the frame limiter is not where build 660 has it (perf.no_loading_cap has no effect)");
        return;
    }
    if (MH_CreateHook(const_cast<void*>(p), reinterpret_cast<void*>(&HookLimiter), reinterpret_cast<void**>(&g_real)) !=
            MH_OK ||
        MH_EnableHook(const_cast<void*>(p)) != MH_OK) {
        LOG_E("load_cap: could not hook the frame limiter");
        return;
    }
    LOG_I("load_cap: on - the game's 60 fps cap while loading is %s (perf.no_loading_cap, live)",
          live_config::Get()->GetBool("perf.no_loading_cap") ? "skipped" : "kept for now");
}

}  // namespace lhpvr::load_cap
