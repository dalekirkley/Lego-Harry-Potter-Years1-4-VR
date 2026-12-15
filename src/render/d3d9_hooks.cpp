// Stage 0 Direct3D 9 hooks.
// Direct3DCreate9 (our export) -> real IDirect3D9 -> hook CreateDevice ->
// hook the device's Present + Reset. In Present we draw a small blinking
// square (features.stage0_marker) as visible proof the mod is inside the game,
// and log a one-line smoke test after ~10 s.
//
// Hooks patch the shared d3d9 code (via MinHook), so they apply to every
// device; we only create them once.
#include <windows.h>
#include <d3d9.h>

#include <MinHook.h>

#include <atomic>

#include "core/config.h"
#include "core/entry.h"
#include "core/status.h"
#include "core/system_d3d9.h"
#include "core/time_scale.h"
#include "diagnostics/frame_grab.h"
#include "vr/xr_bridge.h"
#include "diagnostics/log.h"
#include "diagnostics/mem_scan.h"
#include "input/cutscene_ff.h"
#include "input/xinput_hook.h"
#include "render/camera_hook.h"
#include "ui/vr_options.h"
#include "render/vignette.h"
#include "render/osd.h"
#include "diagnostics/hitch_probe.h"
#include "diagnostics/ex_survey.h"
#include "render/ex_pools.h"
#include "render/hud_panel.h"
#include "diagnostics/sleep_watch.h"
#include "core/load_cap.h"
#include "diagnostics/crash_log.h"
#include "game/collision_guard.h"
#include "render/shader_pairs.h"
#include "render/motion_blur.h"
#include "render/target_ring.h"
#include "render/recon.h"
#include "render/portraits.h"
#include "render/tabletop.h"
#include "core/game_settings.h"

namespace {

bool g_reconInstalled = false;

// Dev aid (render.force_windowed): run in a window so logs/screenshots work.
void ApplyWindowOverride(D3DPRESENT_PARAMETERS* pp) {
    if (!pp) return;
    // Headset: the game draws one eye per frame, paced by the headset (72 Hz ->
    // 144 game frames/s). The monitor's vsync (60 Hz) would halve that, so it
    // is switched off while VR is on.
    if (lhpvr::live_config::Get()->GetBool("features.vr_enabled") &&
        pp->PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE) {
        LOG_I("features.vr_enabled: monitor vsync off (presentation interval 0x%lX -> immediate)",
              pp->PresentationInterval);
        pp->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
    }
    // vr.render_resolution = steamvr: the game's picture size is set by the
    // headset, not the monitor, so it runs windowed (full screen only allows
    // the monitor's own sizes) and the back buffer is exactly that size.
    unsigned vw = 0, vh = 0;
    if (lhpvr::live_config::Get()->GetBool("features.vr_enabled") && lhpvr::game_settings::VrPictureSize(vw, vh)) {
        if (!pp->Windowed) LOG_I("vr picture size: device switched to windowed (headset size %ux%u, not a monitor size)", vw, vh);
        pp->Windowed = TRUE;
        pp->FullScreen_RefreshRateInHz = 0;
        if (pp->BackBufferWidth != vw || pp->BackBufferHeight != vh)
            LOG_W("vr picture size: game asked for %ux%u, headset size is %ux%u - using the game's", pp->BackBufferWidth,
                  pp->BackBufferHeight, vw, vh);
        return;
    }
    if (!lhpvr::live_config::Get()->GetBool("render.force_windowed") || pp->Windowed) return;
    pp->Windowed = TRUE;
    pp->FullScreen_RefreshRateInHz = 0;
    LOG_I("render.force_windowed: switching device to windowed mode");
}

// vtable slots (from d3d9.h interface order)
constexpr int kD3D9_CreateDevice = 16;
bool g_d3dIsEx = false;
bool g_deviceIsEx = false;   // the game's device was made with CreateDeviceEx
D3DPRESENT_PARAMETERS g_pp{};  // the mode it is in now
bool g_havePP = false;  // vr.d3d9ex: the game got an IDirect3D9Ex object
constexpr int kDevice_Reset = 16;
constexpr int kDevice_Present = 17;

using CreateDevice_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDEVTYPE, HWND, DWORD,
                                                   D3DPRESENT_PARAMETERS*, IDirect3DDevice9**);
using Reset_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
using Present_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND,
                                              const RGNDATA*);

CreateDevice_t g_realCreateDevice = nullptr;
Reset_t g_realReset = nullptr;
Present_t g_realPresent = nullptr;
using TestCoop_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*);
TestCoop_t g_realTestCoop = nullptr;
constexpr int kDevice_TestCooperativeLevel = 3;

std::atomic<uint32_t> g_deviceHooked{0}, g_frames{0}, g_markers{0}, g_resets{0};
DWORD g_firstFrameTick = 0;
bool g_smokeLogged = false;
bool g_markerFailLogged = false;

void* VtableSlot(void* comObject, int index) { return (*reinterpret_cast<void***>(comObject))[index]; }

bool Hook(void* target, void* detour, void** original, const char* name) {
    MH_STATUS s = MH_CreateHook(target, detour, original);
    if (s == MH_OK) s = MH_EnableHook(target);
    if (s != MH_OK && s != MH_ERROR_ALREADY_CREATED) {
        LOG_E("hook %s failed: %s", name, MH_StatusToString(s));
        return false;
    }
    LOG_I("hook %s installed at %p", name, target);
    return true;
}

void LogPresentParams(const char* what, const D3DPRESENT_PARAMETERS* pp) {
    if (!pp) return;
    LOG_I("%s: %ux%u fmt=%d windowed=%d buffers=%u swap=%d msaa=%d/%lu refresh=%u interval=0x%X", what,
          pp->BackBufferWidth, pp->BackBufferHeight, pp->BackBufferFormat, pp->Windowed,
          pp->BackBufferCount, pp->SwapEffect, pp->MultiSampleType, pp->MultiSampleQuality,
          pp->FullScreen_RefreshRateInHz, pp->PresentationInterval);
    if (pp->MultiSampleType != D3DMULTISAMPLE_NONE)
        LOG_W("FSAA/multisampling is ON - known to crash this game in the first level; turn FSAA off");
}

// Draw a 24x24 square at (8,8) on the back buffer, blinking green twice a second.
void DrawMarker(IDirect3DDevice9* dev) {
    IDirect3DSurface9* backBuffer = nullptr;
    IDirect3DSurface9* oldTarget = nullptr;
    if (FAILED(dev->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) ||
        FAILED(dev->GetRenderTarget(0, &oldTarget))) {
        if (!g_markerFailLogged) LOG_W("marker: could not get back buffer/render target - marker skipped");
        g_markerFailLogged = true;
        if (backBuffer) backBuffer->Release();
        return;
    }
    // The game uses a PURE device, where Get* for viewport/render states can
    // fail - so we can't always restore them. Only touch state when we must:
    // normally the back buffer is already bound at Present.
    const bool swapTarget = oldTarget != backBuffer;
    D3DVIEWPORT9 vp{};
    const bool haveVp = SUCCEEDED(dev->GetViewport(&vp));
    static bool s_infoLogged = false;
    if (!s_infoLogged) {
        s_infoLogged = true;
        LOG_I("marker: back buffer bound at Present=%d, viewport readable=%d (%lux%lu at %lu,%lu)", !swapTarget,
              haveVp, vp.Width, vp.Height, vp.X, vp.Y);
    }
    if (swapTarget && !haveVp) {
        if (!g_markerFailLogged) LOG_W("marker: back buffer not bound and viewport unreadable (pure device) - marker skipped");
        g_markerFailLogged = true;
        oldTarget->Release();
        backBuffer->Release();
        return;
    }
    if (swapTarget) dev->SetRenderTarget(0, backBuffer);  // resets viewport; restored below

    const bool on = (GetTickCount() / 500) % 2 == 0;
    const D3DRECT r{8, 8, 32, 32};
    if (SUCCEEDED(dev->Clear(1, &r, D3DCLEAR_TARGET, on ? D3DCOLOR_XRGB(0, 230, 60) : D3DCOLOR_XRGB(0, 90, 25),
                             1.0f, 0)))
        ++g_markers;

    if (swapTarget) {
        dev->SetRenderTarget(0, oldTarget);
        dev->SetViewport(&vp);
    }
    oldTarget->Release();
    backBuffer->Release();
}

// vr.d3d9ex (BUG-010): an Ex device's Present can return success codes a
// classic device never does - S_PRESENT_OCCLUDED (window covered, e.g. by
// the SteamVR dashboard) and S_PRESENT_MODE_CHANGED. A 2010 game may take
// anything but D3D_OK as "device lost" and start tearing objects down, so the
// game sees D3D_OK, as it would have before. Logged (first 20 + counts).
HRESULT ShieldPresentResult(HRESULT hr) {
    if (!g_deviceIsEx || hr == D3D_OK) return hr;
    static LONG seen = 0;
    const LONG n = InterlockedIncrement(&seen);
    const bool shield = hr == S_PRESENT_OCCLUDED || hr == S_PRESENT_MODE_CHANGED;
    if (n <= 20 || n % 1000 == 0)
        LOG_W("Present returned 0x%08lX (%s, %ld so far)%s", hr,
              hr == S_PRESENT_OCCLUDED ? "window covered" : hr == S_PRESENT_MODE_CHANGED ? "display mode changed" : "other",
              n, shield ? " - game told D3D_OK" : "");
    return shield ? D3D_OK : hr;
}

HRESULT STDMETHODCALLTYPE HookTestCoop(IDirect3DDevice9* dev) {
    return ShieldPresentResult(g_realTestCoop(dev));  // same Ex-only codes as Present
}

HRESULT STDMETHODCALLTYPE HookPresent(IDirect3DDevice9* dev, const RECT* src, const RECT* dst, HWND wnd,
                                      const RGNDATA* dirty) {
    LARGE_INTEGER presentStart;
    QueryPerformanceCounter(&presentStart);
    const uint32_t frame = ++g_frames;
    if (frame == 1) {
        g_firstFrameTick = GetTickCount();
        LOG_I("first frame presented");
    }
    const auto cfg = lhpvr::live_config::Get();
    // BUG-008: time each part of the mod's Present work; a slow frame names the part
    LARGE_INTEGER qf, q0, q1;
    QueryPerformanceFrequency(&qf);
    double partMs[16] = {};
    int part = 0;
    QueryPerformanceCounter(&q0);
    auto lap = [&]() {
        QueryPerformanceCounter(&q1);
        partMs[part++] = (q1.QuadPart - q0.QuadPart) * 1000.0 / qf.QuadPart;
        q0 = q1;
    };
    lhpvr::hud_panel::OnPresentStart();  // the game's HUD drawing is over for this frame
    lhpvr::ex_pools::OnPresent();       // textures filled since the last frame (render.texture_staging)
    lap();
    lhpvr::vignette::OnPresent(dev);    // comfort vignette, before the shot and the eye copy
    lhpvr::osd::OnPresent(dev);         // adjust readout (view window / edge)
    lhpvr::frame_grab::OnPresent(dev);  // before the marker: the shot shows the game's own image
    lap();
    lhpvr::xr_bridge::OnPresent(dev);   // headset copy, also before the marker
    lhpvr::hud_panel::OnPresent();      // hand the HUD picture of a published pair to the host
    lap();
    if (cfg->GetBool("features.stage0_marker")) DrawMarker(dev);
    if (g_reconInstalled) lhpvr::recon::OnPresent();
    lap();
    lhpvr::camera_hook::OnPresent();
    lap();
    lhpvr::motion_blur::OnPresent();
    lhpvr::target_ring::OnPresent();
    lhpvr::shader_pairs::OnPresent();
    lap();
    lhpvr::tabletop::OnPresent();
    lap();
    lhpvr::xinput_hook::OnPresent();
    lhpvr::cutscene_ff::OnPresent();
    lhpvr::time_scale::OnPresent();
    lhpvr::mem_scan::OnPresent();
    lap();
    {
        static const char* const kPart[] = {"texture uploads", "vignette/osd/shot", "headset copy", "marker/recon",
                                            "camera", "blur/shader pairs", "tabletop", "input/cutscene/clock/scan"};
        double total = 0.0;
        for (int i = 0; i < part; ++i) total += partMs[i];
        static DWORD slowTick = 0;
        static int slowLogged = 0;
        if (total - partMs[2] > 8.0 || partMs[2] > 30.0) {  // the headset copy waits (<= 20 ms) by design
            const DWORD t = GetTickCount();
            if (t - slowTick > 60000) slowTick = t, slowLogged = 0;
            if (slowLogged++ < 20) {
                char b[512];
                int n = 0;
                for (int i = 0; i < part; ++i)
                    if (partMs[i] >= 0.5) n += sprintf_s(b + n, sizeof(b) - n, " %s %.1f", kPart[i], partMs[i]);
                LOG_I("slow mod frame: %.1f ms -%s", total, b);
            }
        }
        lhpvr::hitch_probe::NoteModAfterBridge(total - partMs[0] - partMs[1] - partMs[2]);
    }

    {   // frame rate, every 10 s (performance checks)
        static DWORD fpsTick = lhpvr::time_scale::RealTicks();  // real time: fast-forward scales GetTickCount
        static uint32_t fpsFrames = 0;
        const DWORD now = lhpvr::time_scale::RealTicks();
        if (now - fpsTick >= 10000) {
            LOG_I("fps: %.1f game frames/s", (frame - fpsFrames) * 1000.0 / (now - fpsTick));
            fpsTick = now;
            fpsFrames = frame;
        }
    }
    {   // BUG-010: the last crash went unrecorded - something replaced our
        // crash filter after start-up; put it back every 5 s (chains to theirs)
        static DWORD crashTick = 0;
        const DWORD now = lhpvr::time_scale::RealTicks();
        if (now - crashTick >= 5000) crashTick = now, lhpvr::crash_log::Install();
    }
    if (!g_smokeLogged && GetTickCount() - g_firstFrameTick > 10000) {
        g_smokeLogged = true;
        LOG_I("SMOKE: proxy=ok mode=ACTIVE device_hooked=%u frames=%u markers=%u camera_hook=%s "
              "buildview_calls/frame=%u cameras/frame=%u flags=loaded xr_bridge=%s "
              "controllers=n/a(stage3) assertions=none",
              g_deviceHooked.load(), frame, g_markers.load(), lhpvr::camera_hook::Installed() ? "on" : "off",
              lhpvr::camera_hook::CallsLastFrame(), lhpvr::camera_hook::CamerasLastFrame(),
              lhpvr::xr_bridge::StatusText());
    }
    {
        LARGE_INTEGER now, f;
        QueryPerformanceCounter(&now);
        QueryPerformanceFrequency(&f);
        lhpvr::hitch_probe::OnPresent((now.QuadPart - presentStart.QuadPart) * 1000.0 / f.QuadPart);
        lhpvr::ex_survey::OnPresent();
    }
    LARGE_INTEGER p0, p1, p2;
    QueryPerformanceCounter(&p0);
    const HRESULT hr = g_realPresent(dev, src, dst, wnd, dirty);
    QueryPerformanceCounter(&p1);
    lhpvr::time_scale::FrameBoundary(cfg->GetBool("vr.even_frame_clock") && lhpvr::xr_bridge::HeadsetPaced());
    QueryPerformanceCounter(&p2);
    lhpvr::hitch_probe::NotePresent((p1.QuadPart - p0.QuadPart) * 1000.0 / qf.QuadPart,
                                    (p2.QuadPart - p1.QuadPart) * 1000.0 / qf.QuadPart);
    return ShieldPresentResult(hr);
}

HRESULT STDMETHODCALLTYPE HookReset(IDirect3DDevice9* dev, D3DPRESENT_PARAMETERS* pp) {
    ++g_resets;
    ApplyWindowOverride(pp);
    LogPresentParams("Reset", pp);
    if (g_deviceIsEx && pp && g_havePP && pp->BackBufferWidth == g_pp.BackBufferWidth &&
        pp->BackBufferHeight == g_pp.BackBufferHeight && pp->Windowed == g_pp.Windowed &&
        pp->BackBufferFormat == g_pp.BackBufferFormat && pp->BackBufferCount == g_pp.BackBufferCount &&
        pp->MultiSampleType == g_pp.MultiSampleType) {
        // vr.d3d9ex: an Ex device is never lost, and nothing changes - a real
        // Reset would only fail because of the managed-texture stand-ins
        LOG_I("Reset skipped (D3D9Ex device, same mode)");
        return D3D_OK;
    }
    lhpvr::xr_bridge::OnPreReset();
    const HRESULT hr = g_realReset(dev, pp);
    LOG_I("Reset -> 0x%08lX%s", hr,
          (FAILED(hr) && g_deviceIsEx) ? " (D3D9Ex: mode change needs every DEFAULT resource released; see BUG-001)" : "");
    if (SUCCEEDED(hr) && pp) g_pp = *pp, g_havePP = true;
    return hr;
}

// The game only accepts a picture size from the adapter's mode list. In VR
// the headset's size is added to that list (as the last mode of every
// format), so the game takes it from pcconfig.txt like any screen size.
constexpr int kD3D9_GetAdapterModeCount = 6, kD3D9_EnumAdapterModes = 7;
using GetModeCount_t = UINT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DFORMAT);
using EnumModes_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DFORMAT, UINT, D3DDISPLAYMODE*);
GetModeCount_t g_realGetModeCount = nullptr;
EnumModes_t g_realEnumModes = nullptr;

bool ExtraMode(unsigned& w, unsigned& h) {
    return lhpvr::live_config::Get()->GetBool("features.vr_enabled") && lhpvr::game_settings::VrPictureSize(w, h);
}

// One extra mode per refresh rate the real list has (the game matches its
// ScreenRefreshRate too): rates[] for this adapter/format, filled on demand.
UINT ExtraRates(IDirect3D9* d3d, UINT adapter, D3DFORMAT fmt, UINT n, UINT* rates, UINT maxRates) {
    UINT count = 0;
    for (UINT i = 0; i < n; ++i) {
        D3DDISPLAYMODE m{};
        if (FAILED(g_realEnumModes(d3d, adapter, fmt, i, &m))) continue;
        bool seen = false;
        for (UINT k = 0; k < count; ++k) seen |= rates[k] == m.RefreshRate;
        if (!seen && count < maxRates) rates[count++] = m.RefreshRate;
    }
    return count;
}

UINT STDMETHODCALLTYPE HookGetModeCount(IDirect3D9* d3d, UINT adapter, D3DFORMAT fmt) {
    const UINT n = g_realGetModeCount(d3d, adapter, fmt);
    unsigned w = 0, h = 0;
    UINT rates[16];
    const UINT extra = n && ExtraMode(w, h) ? ExtraRates(d3d, adapter, fmt, n, rates, 16) : 0;
    static int logged = 0;
    if (logged < 4) {
        ++logged;
        LOG_I("GetAdapterModeCount(adapter %u, format %d) = %u + %u headset-size modes", adapter, fmt, n, extra);
    }
    return n + extra;
}

HRESULT STDMETHODCALLTYPE HookEnumModes(IDirect3D9* d3d, UINT adapter, D3DFORMAT fmt, UINT index, D3DDISPLAYMODE* mode) {
    unsigned w = 0, h = 0;
    const UINT n = g_realGetModeCount(d3d, adapter, fmt);
    if (n && index >= n && mode && ExtraMode(w, h)) {
        UINT rates[16];
        const UINT extra = ExtraRates(d3d, adapter, fmt, n, rates, 16);
        if (index - n >= extra) return D3DERR_INVALIDCALL;
        mode->Width = w, mode->Height = h, mode->RefreshRate = rates[index - n], mode->Format = fmt;
        return D3D_OK;
    }
    return g_realEnumModes(d3d, adapter, fmt, index, mode);
}

// ...and the game caps its size at the desktop's, so in VR the "desktop" it
// is told about is at least the headset size (it runs windowed anyway).
constexpr int kD3D9_GetAdapterDisplayMode = 8;
using GetDisplayMode_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3D9*, UINT, D3DDISPLAYMODE*);
GetDisplayMode_t g_realGetDisplayMode = nullptr;

HRESULT STDMETHODCALLTYPE HookGetDisplayMode(IDirect3D9* d3d, UINT adapter, D3DDISPLAYMODE* mode) {
    const HRESULT hr = g_realGetDisplayMode(d3d, adapter, mode);
    unsigned w = 0, h = 0;
    if (SUCCEEDED(hr) && mode && adapter == 0 && ExtraMode(w, h) && (mode->Width < w || mode->Height < h)) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            LOG_I("GetAdapterDisplayMode: desktop %ux%u reported as %ux%u (headset size)", mode->Width, mode->Height, w, h);
        }
        mode->Width = w, mode->Height = h;
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE HookCreateDevice(IDirect3D9* d3d, UINT adapter, D3DDEVTYPE type, HWND focus,
                                           DWORD flags, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** out) {
    ApplyWindowOverride(pp);
    // Headset: the copy worker (xr_bridge) collects eye images from a second
    // thread, which D3D9 only allows on a multithreaded device (fear-vr AD-006).
    if (lhpvr::live_config::Get()->GetBool("features.vr_enabled") && lhpvr::live_config::Get()->GetBool("vr.copy_worker"))
        flags |= D3DCREATE_MULTITHREADED;
    LogPresentParams("CreateDevice", pp);
    LOG_I("CreateDevice: adapter=%u type=%d flags=0x%08lX%s", adapter, type, flags,
          (flags & D3DCREATE_PUREDEVICE) ? " (PURE device)" : "");
    HRESULT hr = E_FAIL;
    bool ex = false;
    static bool inEx = false;  // CreateDeviceEx might come back through CreateDevice
    if (g_d3dIsEx && pp && out && !inEx) {
        // vr.d3d9ex: same device, created as D3D9Ex so eye pictures can be shared on the GPU
        D3DDISPLAYMODEEX mode{sizeof(mode), pp->BackBufferWidth, pp->BackBufferHeight, pp->FullScreen_RefreshRateInHz,
                              pp->BackBufferFormat, D3DSCANLINEORDERING_PROGRESSIVE};
        IDirect3DDevice9Ex* devEx = nullptr;
        inEx = true;
        hr = static_cast<IDirect3D9Ex*>(d3d)->CreateDeviceEx(adapter, type, focus, flags, pp, pp->Windowed ? nullptr : &mode,
                                                             &devEx);
        inEx = false;
        LOG_I("CreateDeviceEx -> 0x%08lX device=%p", hr, SUCCEEDED(hr) ? devEx : nullptr);
        if (SUCCEEDED(hr)) {
            *out = devEx;
            ex = true;
        }
    }
    if (!ex) {
        hr = g_realCreateDevice(d3d, adapter, type, focus, flags, pp, out);
        LOG_I("CreateDevice -> 0x%08lX device=%p", hr, (SUCCEEDED(hr) && out) ? *out : nullptr);
    }
    if (ex && !lhpvr::ex_pools::Install(*out)) {
        // without stand-ins the game's managed textures would fail: use a classic device
        (*out)->Release();
        *out = nullptr;
        ex = false;
        LOG_E("vr.d3d9ex: falling back to a classic D3D9 device");
        hr = g_realCreateDevice(d3d, adapter, type, focus, flags, pp, out);
    }
    g_deviceIsEx = ex;
    if (SUCCEEDED(hr) && pp) g_pp = *pp, g_havePP = true;
    if (SUCCEEDED(hr) && out && *out && !g_realPresent) {
        bool ok = Hook(VtableSlot(*out, kDevice_Present), reinterpret_cast<void*>(&HookPresent),
                       reinterpret_cast<void**>(&g_realPresent), "IDirect3DDevice9::Present");
        ok &= Hook(VtableSlot(*out, kDevice_Reset), reinterpret_cast<void*>(&HookReset),
                   reinterpret_cast<void**>(&g_realReset), "IDirect3DDevice9::Reset");
        if (g_deviceIsEx)
            Hook(VtableSlot(*out, kDevice_TestCooperativeLevel), reinterpret_cast<void*>(&HookTestCoop),
                 reinterpret_cast<void**>(&g_realTestCoop), "IDirect3DDevice9::TestCooperativeLevel");
        g_deviceHooked = ok ? 1 : 0;
        lhpvr::camera_hook::Install();
        lhpvr::vr_options::Install();
        lhpvr::portraits::Install();
        lhpvr::collision_guard::Install();
        lhpvr::motion_blur::Install(*out);
        lhpvr::portraits::InstallDeviceHooks(*out);
        lhpvr::xinput_hook::Install();
        lhpvr::time_scale::Install();
        lhpvr::sleep_watch::Install();
        lhpvr::load_cap::Install();
        lhpvr::xr_bridge::OnDeviceCreated(*out);
        if (lhpvr::live_config::Get()->GetBool("diagnostics.recon")) {
            lhpvr::recon::InstallDeviceHooks(*out);
            g_reconInstalled = true;
        }
        lhpvr::hitch_probe::Install(*out, g_reconInstalled);
        lhpvr::hud_panel::Install(*out, g_deviceIsEx, g_reconInstalled);
        lhpvr::target_ring::Install(*out, g_reconInstalled,
                                    g_reconInstalled || lhpvr::hud_panel::OwnsIndexedDraw());
        lhpvr::ex_survey::Install(*out);
        lhpvr::shader_pairs::Install();
        lhpvr::crash_log::Install();
    }
    return hr;
}

}  // namespace

extern "C" IDirect3D9* WINAPI LhpDirect3DCreate9(UINT sdkVersion) {
    lhpvr::entry::EnsureStarted();
    using Create_t = IDirect3D9*(WINAPI*)(UINT);
    static const auto real = reinterpret_cast<Create_t>(lhpvr::SystemD3D9Proc("Direct3DCreate9"));
    if (!real) {
        LOG_E("system d3d9.dll Direct3DCreate9 not found (error %lu)", lhpvr::SystemD3D9LoadError());
        SetLastError(lhpvr::SystemD3D9LoadError());
        return nullptr;
    }
    IDirect3D9* d3d = nullptr;
    const auto cfg = lhpvr::live_config::Get();
    if (lhpvr::entry::GetMode() == lhpvr::entry::Mode::Active && cfg->GetBool("features.vr_enabled") &&
        cfg->GetBool("vr.d3d9ex")) {
        // vr.d3d9ex (BUG-001): an Ex object, so CreateDevice can make a D3D9Ex device
        using CreateEx_t = HRESULT(WINAPI*)(UINT, IDirect3D9Ex**);
        const auto createEx = reinterpret_cast<CreateEx_t>(lhpvr::SystemD3D9Proc("Direct3DCreate9Ex"));
        IDirect3D9Ex* d3dEx = nullptr;
        if (createEx && SUCCEEDED(createEx(sdkVersion, &d3dEx)) && d3dEx) {
            d3d = d3dEx;
            g_d3dIsEx = true;
        } else {
            LOG_W("vr.d3d9ex: Direct3DCreate9Ex unavailable - classic D3D9");
        }
    }
    if (!d3d) d3d = real(sdkVersion);
    LOG_I("Direct3DCreate9(sdk=%u) -> %p%s", sdkVersion, d3d, g_d3dIsEx ? " (D3D9Ex object)" : "");
    if (d3d && lhpvr::entry::GetMode() == lhpvr::entry::Mode::Active && !g_realCreateDevice) {
        Hook(VtableSlot(d3d, kD3D9_CreateDevice), reinterpret_cast<void*>(&HookCreateDevice),
             reinterpret_cast<void**>(&g_realCreateDevice), "IDirect3D9::CreateDevice");
        Hook(VtableSlot(d3d, kD3D9_GetAdapterModeCount), reinterpret_cast<void*>(&HookGetModeCount),
             reinterpret_cast<void**>(&g_realGetModeCount), "IDirect3D9::GetAdapterModeCount");
        Hook(VtableSlot(d3d, kD3D9_EnumAdapterModes), reinterpret_cast<void*>(&HookEnumModes),
             reinterpret_cast<void**>(&g_realEnumModes), "IDirect3D9::EnumAdapterModes");
        Hook(VtableSlot(d3d, kD3D9_GetAdapterDisplayMode), reinterpret_cast<void*>(&HookGetDisplayMode),
             reinterpret_cast<void**>(&g_realGetDisplayMode), "IDirect3D9::GetAdapterDisplayMode");
    }
    return d3d;
}

extern "C" void __stdcall LhpVr_GetStatus(LhpVrStatus* out) {
    if (!out) return;
    *out = {};
    out->size = sizeof(LhpVrStatus);
    out->active = lhpvr::entry::GetMode() == lhpvr::entry::Mode::Active ? 1 : 0;
    out->deviceHooked = g_deviceHooked;
    out->framesPresented = g_frames;
    out->markersDrawn = g_markers;
    out->resets = g_resets;
}
