#include "render/portraits.h"

#include <windows.h>

#include <MinHook.h>

#include <cstring>

#include "core/config.h"
#include "diagnostics/log.h"
#include "render/recon.h"
#include "render/tabletop.h"

namespace lhpvr::portraits {

namespace {

// --- Picture sizing (0x981EA0, __thiscall, 4 stack args, ret 0x10) ---------
// this = render-to-texture object: +0x10/+0x14 requested width/height,
// +0x20/+0x24 pixels needed this frame. Args: (corners, corner data, camera,
// extra). With no corners the engine itself uses the full requested size.
constexpr uintptr_t kSizeRva = 0x981EA0 - 0x400000;
const unsigned char kSizeSig[] = {0x56, 0x8B, 0x74, 0x24, 0x08, 0x85, 0xF6, 0x74, 0x36,
                                  0x8B, 0x54, 0x24, 0x0C, 0x85, 0xD2, 0x74};
using Size_t = char(__fastcall*)(void* self, void* edx, void* corners, void* data, void* camera, int extra);
Size_t g_realSize = nullptr;
bool g_installed = false;
unsigned g_held = 0;

bool IsPortraitPicture(void* self) {
    __try {
        const int* o = static_cast<const int*>(self);
        return o[0x10 / 4] == 512 && o[0x14 / 4] == 512;  // portraits ask for 512x512 (0x7B5762)
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// +0x40..+0x4C: the part of the portrait camera's view the picture shows
// (x, y, width, height; the pass hands it to 0x958170 at 0x981F4A). The game
// fits it to the canvas's visible part on screen; in the headset that came
// out 0 wide (an infinite projection) or a narrow strip. Whole view instead.
void WholeWindow(void* self) {
    __try {
        float* w = reinterpret_cast<float*>(static_cast<char*>(self) + 0x40);
        w[0] = 0.f;
        w[1] = 0.f;
        w[2] = 1.f;
        w[3] = 1.f;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

char __fastcall HookSize(void* self, void* edx, void* corners, void* data, void* camera, int extra) {
    if (corners && tabletop::FrameEye() >= 0 && IsPortraitPicture(self) &&
        live_config::Get()->GetBool("render.portraits_steady")) {
        WholeWindow(self);
        if (g_held++ == 0)
            LOG_I("portraits: portrait picture %p drawn whole at its full 512x512, not cut and sized from the eye's view (render.portraits_steady)",
                  self);
        return g_realSize(self, edx, nullptr, data, camera, extra);
    }
    return g_realSize(self, edx, corners, data, camera, extra);
}

// --- StretchRect: only feeds the recon frame dump --------------------------
constexpr int kStretchRect = 34;
using StretchRect_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*,
                                                  const RECT*, D3DTEXTUREFILTERTYPE);
StretchRect_t g_realStretch = nullptr;
bool g_deviceHooked = false;

HRESULT STDMETHODCALLTYPE HookStretch(IDirect3DDevice9* d, IDirect3DSurface9* src, const RECT* sr, IDirect3DSurface9* dst,
                                      const RECT* dr, D3DTEXTUREFILTERTYPE f) {
    recon::NoteStretch(src, sr, dst, dr, static_cast<int>(f));
    return g_realStretch(d, src, sr, dst, dr, f);
}

}  // namespace

bool Install() {
    if (g_installed) return true;
    auto* target = reinterpret_cast<unsigned char*>(reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + kSizeRva);
    if (IsBadReadPtr(target, sizeof(kSizeSig)) || memcmp(target, kSizeSig, sizeof(kSizeSig)) != 0) {
        LOG_E("portraits: picture-sizing code not as expected at %p - render.portraits_steady unavailable", target);
        return false;
    }
    if (MH_CreateHook(target, reinterpret_cast<void*>(&HookSize), reinterpret_cast<void**>(&g_realSize)) != MH_OK ||
        MH_EnableHook(target) != MH_OK) {
        LOG_E("portraits: picture-sizing hook failed - render.portraits_steady unavailable");
        return false;
    }
    g_installed = true;
    LOG_I("portraits: picture sizing hooked at %p (render.portraits_steady)", target);
    return true;
}

void InstallDeviceHooks(IDirect3DDevice9* device) {
    if (g_deviceHooked || !device) return;
    void* target = (*reinterpret_cast<void***>(device))[kStretchRect];
    if (MH_CreateHook(target, reinterpret_cast<void*>(&HookStretch), reinterpret_cast<void**>(&g_realStretch)) == MH_OK &&
        MH_EnableHook(target) == MH_OK)
        g_deviceHooked = true;
}

}  // namespace lhpvr::portraits
