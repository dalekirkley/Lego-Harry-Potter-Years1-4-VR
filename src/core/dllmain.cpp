// DllMain does almost nothing on purpose: Windows holds a global lock here
// (the "loader lock"), so all real start-up happens on the game's first call
// to Direct3DCreate9 (see entry.cpp).
#include <windows.h>

#include "core/entry.h"

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        lhpvr::entry::SetModule(module);
    } else if (reason == DLL_PROCESS_DETACH && reserved == nullptr) {
        lhpvr::entry::Shutdown();  // FreeLibrary only; skip on process exit
    }
    return TRUE;
}
