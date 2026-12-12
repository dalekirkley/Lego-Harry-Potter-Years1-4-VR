// Developer benchmark (32-bit): compiles shaders recorded with dev.shader_dump
// under different compilers/options and reports time and whether the result
// matches the game's own compile. Usage: shader_bench <dump folder>
#include <windows.h>
#include <unknwn.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

struct ID3DXBufferLike : IUnknown {
    virtual void* __stdcall GetBufferPointer() = 0;
    virtual DWORD __stdcall GetBufferSize() = 0;
};
using DxCompile_t = HRESULT(WINAPI*)(const char*, UINT, const void*, void*, const char*, const char*, DWORD,
                                     ID3DXBufferLike**, ID3DXBufferLike**, IUnknown**);
using D3DCompile_t = HRESULT(WINAPI*)(const void*, SIZE_T, const char*, const void*, void*, const char*, const char*,
                                      UINT, UINT, ID3DXBufferLike**, ID3DXBufferLike**);

struct Shader {
    std::string name, entry, profile, src;
    DWORD flags = 0;
    double gameMs = 0;
};

static double Ms(LARGE_INTEGER a, LARGE_INTEGER b) {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return (b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::vector<Shader> shaders;
    WIN32_FIND_DATAA fd;
    const std::string dir = argv[1];
    HANDLE h = FindFirstFileA((dir + "\\*.txt").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return 2;
    do {
        FILE* f = nullptr;
        if (fopen_s(&f, (dir + "\\" + fd.cFileName).c_str(), "rb") || !f) continue;
        std::string all;
        char buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) all.append(buf, n);
        fclose(f);
        const size_t nl = all.find('\n');
        Shader s;
        s.name = fd.cFileName;
        char e[64] = {}, p[16] = {};
        unsigned long fl = 0;
        sscanf_s(all.c_str(), "// entry=%63s profile=%15s flags=0x%lx ms=%lf", e, 64u, p, 16u, &fl, &s.gameMs);
        s.entry = e, s.profile = p, s.flags = fl;
        s.src = all.substr(nl + 1);
        shaders.push_back(std::move(s));
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    const int limit = argc > 2 ? atoi(argv[2]) : static_cast<int>(shaders.size());
    if (static_cast<int>(shaders.size()) > limit) shaders.resize(limit);

    HMODULE dx = LoadLibraryA("d3dx9_41.dll");
    HMODULE dc = LoadLibraryA("d3dcompiler_47.dll");
    auto dxCompile = dx ? reinterpret_cast<DxCompile_t>(GetProcAddress(dx, "D3DXCompileShader")) : nullptr;
    auto d3dCompile = dc ? reinterpret_cast<D3DCompile_t>(GetProcAddress(dc, "D3DCompile")) : nullptr;
    printf("%zu shaders, d3dx9_41 %s, d3dcompiler_47 %s\n", shaders.size(), dxCompile ? "ok" : "MISSING",
           d3dCompile ? "ok" : "MISSING");
    if (!dxCompile) return 3;

    if (argc > 3 && std::string(argv[3]) == "pair") {
        // vertex shader on this thread while its pixel shader compiles on a second thread
        struct Job {
            DxCompile_t fn;
            const Shader* s;
            std::string out;
        };
        auto compileOne = [&](const Shader& s) {
            ID3DXBufferLike *out = nullptr, *err = nullptr;
            IUnknown* ct = nullptr;
            std::string code;
            if (SUCCEEDED(dxCompile(s.src.data(), static_cast<UINT>(s.src.size()), nullptr, nullptr, s.entry.c_str(),
                                    s.profile.c_str(), s.flags, &out, &err, &ct)) && out)
                code.assign(static_cast<char*>(out->GetBufferPointer()), out->GetBufferSize());
            if (out) out->Release();
            if (err) err->Release();
            if (ct) ct->Release();
            return code;
        };
        std::vector<std::string> seq(shaders.size());
        LARGE_INTEGER a, b;
        QueryPerformanceCounter(&a);
        for (size_t i = 0; i < shaders.size(); ++i) seq[i] = compileOne(shaders[i]);
        QueryPerformanceCounter(&b);
        const double tSeq = Ms(a, b);
        int same = 0;
        QueryPerformanceCounter(&a);
        for (size_t i = 0; i + 1 < shaders.size(); i += 2) {
            Job j{dxCompile, &shaders[i + 1], {}};
            struct Ctx { decltype(compileOne)* f; Job* j; } ctx{&compileOne, &j};
            HANDLE t = CreateThread(nullptr, 0, [](void* p) -> DWORD {
                auto* c = static_cast<Ctx*>(p);
                c->j->out = (*c->f)(*c->j->s);
                return 0;
            }, &ctx, 0, nullptr);
            const std::string vs = compileOne(shaders[i]);
            WaitForSingleObject(t, INFINITE);
            CloseHandle(t);
            same += (vs == seq[i]) + (j.out == seq[i + 1]);
        }
        QueryPerformanceCounter(&b);
        printf("sequential %.0f ms, pairs in parallel %.0f ms, identical results %d/%zu\n", tSeq, Ms(a, b), same,
               shaders.size() / 2 * 2);
        return 0;
    }
    // baseline: game flags, d3dx9_41
    std::vector<std::string> base(shaders.size());
    struct Variant {
        const char* name;
        bool newCompiler;
        DWORD flags;  // replaces 0x200 bits; ~0u = game's own
    };
    const Variant variants[] = {
        {"d3dx9_41 game flags (0x200 avoid flow control)", false, ~0u},
        {"d3dx9_41 + skip validation", false, 0x200 | 0x2},
        {"d3dx9_41 optimisation level 0", false, 0x200 | 0x4000},
        {"d3dx9_41 no 'avoid flow control'", false, 0},
        {"d3dx9_41 skip optimisation", false, 0x200 | 0x4},
        {"d3dcompiler_47 game flags", true, ~0u},
        {"d3dcompiler_47 optimisation level 0", true, 0x200 | 0x4000},
    };
    for (const Variant& v : variants) {
        if (v.newCompiler && !d3dCompile) continue;
        std::vector<double> times;
        int fails = 0, same = 0;
        size_t bytes = 0, baseBytes = 0;
        for (size_t i = 0; i < shaders.size(); ++i) {
            const Shader& s = shaders[i];
            const DWORD fl = v.flags == ~0u ? s.flags : v.flags;
            ID3DXBufferLike *out = nullptr, *err = nullptr;
            IUnknown* ct = nullptr;
            LARGE_INTEGER a, b;
            QueryPerformanceCounter(&a);
            HRESULT r = v.newCompiler ? d3dCompile(s.src.data(), s.src.size(), nullptr, nullptr, nullptr,
                                                   s.entry.c_str(), s.profile.c_str(), fl, 0, &out, &err)
                                      : dxCompile(s.src.data(), static_cast<UINT>(s.src.size()), nullptr, nullptr,
                                                  s.entry.c_str(), s.profile.c_str(), fl, &out, &err, &ct);
            QueryPerformanceCounter(&b);
            times.push_back(Ms(a, b));
            if (FAILED(r) || !out) {
                if (fails++ == 0 && err)
                    printf("   first failure %s: %.300s\n", s.name.c_str(), static_cast<char*>(err->GetBufferPointer()));
            } else {
                std::string code(static_cast<char*>(out->GetBufferPointer()), out->GetBufferSize());
                bytes += code.size();
                if (&v == &variants[0]) base[i] = code;
                if (!base[i].empty()) {
                    baseBytes += base[i].size();
                    if (code == base[i]) ++same;
                }
            }
            if (out) out->Release();
            if (err) err->Release();
            if (ct) ct->Release();
        }
        std::vector<double> t = times;
        std::sort(t.begin(), t.end());
        double total = 0;
        for (double x : t) total += x;
        printf("%-48s median %6.2f ms  p90 %6.2f  max %6.2f  total %7.0f ms  fails %d  identical %d/%zu  size %.2fx\n",
               v.name, t[t.size() / 2], t[t.size() * 9 / 10], t.back(), total, fails, same, shaders.size(),
               baseBytes ? static_cast<double>(bytes) / baseBytes : 0.0);
    }
    return 0;
}
