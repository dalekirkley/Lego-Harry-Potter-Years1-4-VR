# Decisions (append-only)

### D-001 — Phase 1 is tabletop, first-person deferred
Date: 2026-12-08  Stage: setup
Chose: tabletop / diorama view with 6DoF head tracking and controllers acting as a gamepad.
Rejected for Phase 1: first-person with motion-controlled wand.
Why: user's choice. It matches the game's third-person design (puzzles, building, co-op framing), is comfortable for long seated sessions, and needs far less engine surgery.
Cost: physics hands, wand gestures and IK are not in Phase 1. Revisit as Phase 2.

### D-002 — Build path: hybrid on fear-vr's D3D9→OpenXR bridge
Date: 2026-12-08  Stage: setup
Chose: our own mod; reuse the architecture (and, where it fits, code) of DR-89/fear-vr: a 32-bit `d3d9.dll` proxy in the game process plus a 64-bit host owning the OpenXR session via XR_KHR_D3D11_enable, with shared-memory IPC (poses, FOV, shared textures, heartbeat). If the host dies, the game continues flat.
License: fear-vr self-written code is MIT; dependencies are listed in its THIRD_PARTY_NOTICES.md. Record the cloned commit hash here and credit it in README.
Rejected: from scratch (re-solves a solved problem); Vireio Perception (LGPL/GPL, outdated OpenVR-only HMD support); d9vr (MIT but tiny, OpenVR-only, inactive); vorpX (closed source, not buildable on).
Known cost: plain D3D9 (non-Ex) needs a CPU readback per eye per frame per fear-vr's notes; zero-copy only if the device is D3D9Ex. Investigate upgrading the game's device to D3D9Ex in the proxy (Stage 2).
