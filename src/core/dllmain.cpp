// DllMain does almost nothing on purpose: Windows holds a global lock here
// (the "loader lock"), so all real start-up happens on the game's first call
// to Direct3DCreate9 (see entry.cpp). The one exception is the game's own
// settings file, which the game reads before that call; game_settings uses
// only plain file calls, which are safe here.
#include <windows.h>

#include "core/entry.h"
#include "core/game_settings.h"

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        lhpvr::entry::SetModule(module);
        lhpvr::game_settings::ApplyEarly(module);
    } else if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
        lhpvr::entry::Shutdown();  // FreeLibrary only; skip on process exit
    }
    return TRUE;
}
