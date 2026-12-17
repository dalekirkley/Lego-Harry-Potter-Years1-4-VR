#include <atomic>
#include <cstdio>
#include <cstring>

#include "render/camera_hook.h"
#include "render/target_ring.h"
#include "diagnostics/frame_grab.h"

#include <windows.h>
#include <d3d9.h>

#include <cstdio>
#include <string>

#include "core/entry.h"
#include "diagnostics/log.h"

namespace lhpvr::frame_grab {

bool WriteBmp(const wchar_t* path, const void* pixels, int width, int height, int pitch) {
    FILE* f = nullptr;
    if (_wfopen_s(&f, path, L"wb") != 0 || !f) return false;
    BITMAPFILEHEADER fh{};
    BITMAPINFOHEADER ih{};
    const DWORD imageBytes = static_cast<DWORD>(width) * height * 4;
    fh.bfType = 0x4D42;  // "BM"
    fh.bfOffBits = sizeof(fh) + sizeof(ih);
    fh.bfSize = fh.bfOffBits + imageBytes;
    ih.biSize = sizeof(ih);
    ih.biWidth = width;
    ih.biHeight = -height;  // top-down rows
    ih.biPlanes = 1;
    ih.biBitCount = 32;
    ih.biCompression = BI_RGB;
    ih.biSizeImage = imageBytes;
    bool ok = fwrite(&fh, sizeof(fh), 1, f) == 1 && fwrite(&ih, sizeof(ih), 1, f) == 1;
    const auto* row = static_cast<const unsigned char*>(pixels);
    for (int y = 0; ok && y < height; ++y, row += pitch) {
        // X8R8G8B8 has an undefined top byte: force opaque so viewers show it.
        static thread_local std::basic_string<unsigned char> line;
        line.assign(row, row + static_cast<size_t>(width) * 4);
        for (int x = 0; x < width; ++x) line[static_cast<size_t>(x) * 4 + 3] = 0xFF;
        ok = fwrite(line.data(), 1, line.size(), f) == line.size();
    }
    fclose(f);
    return ok;
}

namespace {

bool Grab(IDirect3DDevice9* device, const std::wstring& out) {
    IDirect3DSurface9* back = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back))) return false;
    D3DSURFACE_DESC d{};
    back->GetDesc(&d);
    bool ok = false;
    IDirect3DSurface9* sys = nullptr;
    if (d.MultiSampleType == D3DMULTISAMPLE_NONE &&
        (d.Format == D3DFMT_X8R8G8B8 || d.Format == D3DFMT_A8R8G8B8) &&
        SUCCEEDED(device->CreateOffscreenPlainSurface(d.Width, d.Height, d.Format, D3DPOOL_SYSTEMMEM, &sys, nullptr)) &&
        SUCCEEDED(device->GetRenderTargetData(back, sys))) {
        D3DLOCKED_RECT lr{};
        if (SUCCEEDED(sys->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
            ok = WriteBmp(out.c_str(), lr.pBits, static_cast<int>(d.Width), static_cast<int>(d.Height), lr.Pitch);
            sys->UnlockRect();
        }
    }
    if (sys) sys->Release();
    back->Release();
    LOG_I("frame_grab: %ux%u fmt=%u msaa=%u -> %s", d.Width, d.Height, static_cast<unsigned>(d.Format),
          static_cast<unsigned>(d.MultiSampleType), ok ? "lhpvr_shot.bmp" : "FAILED");
    return ok;
}

}  // namespace

std::atomic<int> g_snapNo{0};
std::atomic<bool> g_snapWanted{false};
int g_snapEye = 0;
int g_snapNoNow = 0;
int g_snapStamp = 0;  // HHMMSS when the session's first snapshot was taken (names never repeat across sessions)

void OnPresent(IDirect3DDevice9* device) {
    if (g_snapEye > 0) {  // snapshot: this picture and the next = both eyes
        wchar_t name[64];
        swprintf_s(name, L"\\lhpvr-logs\\snap-%06d-%02d-eye%d.bmp", g_snapStamp, g_snapNoNow, 3 - g_snapEye);
        Grab(device, entry::ModDir() + name);
        --g_snapEye;
        return;
    }
    if (g_snapWanted.exchange(false)) {
        g_snapNoNow = ++g_snapNo;
        SYSTEMTIME st;
        GetLocalTime(&st);
        g_snapStamp = st.wHour * 10000 + st.wMinute * 100 + st.wSecond;
        g_snapEye = 2;
        LOG_I("SNAPSHOT %02d pictures: lhpvr-logs\\snap-%06d-%02d-eye1/2.bmp", g_snapNoNow, g_snapStamp, g_snapNoNow);
    }
    // "pair" in the trigger file: this picture and the next one (in the
    // headset the eyes alternate, so that is one of each eye)
    static int pairLeft = 0;
    if (pairLeft > 0) {
        --pairLeft;
        Grab(device, entry::ModDir() + L"\\lhpvr_shot2.bmp");
        return;
    }
    static DWORD lastPoll = 0;
    const DWORD now = GetTickCount();
    if (now - lastPoll < 250) return;
    lastPoll = now;
    const std::wstring trigger = entry::ModDir() + L"\\lhpvr_shot";
    if (GetFileAttributesW(trigger.c_str()) == INVALID_FILE_ATTRIBUTES) return;
    char what[16] = {};
    if (FILE* f = _wfopen(trigger.c_str(), L"rb")) {
        fread(what, 1, sizeof(what) - 1, f);
        fclose(f);
    }
    DeleteFileW(trigger.c_str());
    Grab(device, entry::ModDir() + L"\\lhpvr_shot.bmp");
    if (strncmp(what, "pair", 4) == 0) pairLeft = 1;
    if (strncmp(what, "snap", 4) == 0) {  // the player's snapshot button, for tests
        LOG_I("SNAPSHOT %02d taken by a test file", Snapshot());
        camera_hook::Snapshot();
    }
}

int Snapshot() {
    g_snapWanted = true;
    target_ring::DebugBurst();  // the rings of that moment, in the log
    return g_snapNo.load() + 1;
}

}  // namespace lhpvr::frame_grab
