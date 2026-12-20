# Third-party notices

This mod includes or builds on the following open-source work. No game files are included or redistributed.

## F.E.A.R. VR (DR-89/fear-vr) — MIT License
Copyright (c) 2026 F.E.A.R. VR contributors.
Used: the 64-bit OpenXR host (`lhpvr-host.exe`, built from `third_party/fear-vr/src/host64` at commit `85b3af16` with our patches, see below) and its shared-memory protocol header (`src/common`). The game-side bridge in `src/vr/xr_bridge.cpp` is our own code written against that protocol, following fear-vr's design (D-002, D-009).
Full license text: `third_party/fear-vr/LICENSE`.

## MinHook — BSD 2-Clause License
Copyright (C) 2009-2017 Tsuda Kageyu. Full license text: `third_party/minhook/LICENSE.txt`.

## OpenXR SDK (Khronos Group) — Apache License 2.0
Used by the host (`release-1.1.65`). Full license text: `third_party/openxr-sdk/LICENSE`.

**Modifications to fear-vr:** we build fear-vr's host and use its protocol header with our patches in `host/patches/` applied (Steam Frame controllers, the flat and 3D movie screens, the view edge fade, the play-area message, the HUD panel, live supersampling and frame checks). The patches are under the same MIT licence.
