# Phase plan

Mode: agentic
Gate: hard (Stages 0–4), revisit after Stage 4

## Status — LEGO Harry Potter 1–4 VR (Tabletop) — 2026-12-08
Mode: agentic | Gate: hard | Stage 1 of 10 (Stage 0 passed 2026-12-08)

✅ Built and tested   Stage 0: mod loads in the game, log, settings file with live reload, safe mode, version check, uninstall-to-stock, "mod loaded" marker (PLAYTEST-0 passed)
🔧 Built, not yet tested   Nothing
🚧 In progress   Nothing — Stage 1 (camera ownership) ready to start
⬜ Not started   Camera ownership · stereo · Frame controls as gamepad (handedness swap) · table controls/comfort · HUD/menus/cutscenes/audio · in-VR settings · packaging
❌ Won't be in Phase 1   First-person view, physics wand hands, full-body IK — deferred to a later phase (D-001)
❓ Need from you   Q-007 Steam update setting (before Stage 1 hooks) · Q-006 OpenXR runtime Pimax→SteamVR (before Stage 2)
🐞 Open bugs   None
▶ Next   You: set Steam to update only on launch (Q-007). Me: Stage 1 — find the game's camera.

---

## Phase 1 — Tabletop VR (this plan)
The world is shown as a living LEGO diorama in front of a seated player at true stereo depth, with full 6DoF head tracking. The game is played with the Steam Frame controllers acting as a gamepad. The "table" follows the active character smoothly and can be grabbed, moved, rotated and scaled by hand.

Stage mapping from the wizard template: Stages 5–7 (physics hands, weapons, IK) are replaced by Stage 5T (table interaction) and an optional Stage 6T (wand pointer). They come back in Phase 2 (first-person).

### Prerequisites (before Stage 0)
- [x] Build tools: Git 2.56.1, CMake 4.4.4, VS 2022 Build Tools, OpenXR SDK 1.1.65, MinHook 1.3.4 (D-003)
- [x] Game launches flat once (by Claude, 2026-12-08); FSAA already 0; default 1024×768 fullscreen 120 Hz
- [x] Back up untouched game folder — exe copied + all file hashes in `backups/stock-buildid-660/` (2026-12-08). Saves backed up after PLAYTEST-0 (`tools\backup_saves.ps1`)
- [ ] Steam: set the game to update only when launched (Q-007). Exe SHA-256 `6EE3DC4C…54B00`, buildid 660 — recorded
- [ ] SteamVR works (any VR title); active OpenXR runtime is currently **Pimax** → switch to SteamVR (Q-006)
- [x] `git init`, first commit of this scaffold
- [x] Clone DR-89/fear-vr for reference; commit `85b3af16` + MIT recorded in D-002

### Stage 0 — Recon and entry
#### Stage 0 brief
Goal: our code runs inside the game, logs, shows a visible marker, and steps aside on request.
Entry rung: (3) proxy library the game already loads by name — `d3d9.dll` in the game folder, forwarding every export to the system's SysWOW64 d3d9.dll. No official mod API or managed runtime exists (rungs 1–2 unavailable).
Unknowns: does the game load d3d9 from its own folder first (expected — d3d9 isn't a KnownDLL)? Does d3dx9 route D3DPERF calls through us (it must work either way)?
Hypotheses: H1 game calls Direct3DCreate9 once at startup → we hook IDirect3D9::CreateDevice → IDirect3DDevice9::Present. H2 drawing a small blinking square at the top-left in Present is visible in the flat game and harmless.
Plan: build proxy + config + log + safe mode + exe hash check → test harness (own tiny D3D9 app) proves forwarding, marker, safe mode, unknown-exe refusal → install script → you launch the game flat once.
Verify: harness tests green; PLAYTEST-0 (flat, no headset).
Risk: all init deferred out of DllMain (loader lock); unknown exe → passthrough only.
Flags: `features.vr_enabled`, `features.stage0_marker`, `core.allow_unknown_exe`.
- [x] Verify 32-bit + D3D9 vs D3D9Ex from PE imports — 32-bit, plain D3D9, XInput 1.3 (2026-12-08)
- [x] d3d9.dll proxy loads, logs to `lhpvr.log`, forwards all 23 exports; marker visible; game plays identically flat (PLAYTEST-0 passed 2026-12-08)
- [x] Safe mode (flag file `lhpvr_safe_mode`; `features.vr_enabled=false`), config validation, feature flags, hot reload — harness suite + real game (safe mode). VR-init-failure → flat comes with Stage 2
- [x] Exe hash check: unknown builds → passthrough (harness) ; known build 660 → active (real game)
- [x] Uninstall = `tools\uninstall.ps1` deletes our files and verifies all 10 game files against stock hashes (done 2026-12-08)
- No-headset checks: `build\bin\Release\unit_tests.exe` (22) + `tests\run_stage0.ps1` (7 scenarios) — all green
Exit: mod loads, logs, steps aside on request, game restorable.

### Stage 1 — Camera ownership (tabletop)
- [ ] Find the view + projection matrices (frame capture → constant registers; names; value hunting)
- [ ] Find the follow camera's target (active character position)
- [ ] Define table space: anchor = smoothed character position (configurable follow speed, deadzone), world scale factor (default: diorama-sized), yaw locked unless the user rotates
- [ ] Replace the game's view with head pose in table space; no roll, shake or camera swings reach the head, in any state (cutscenes, boss cams, deaths, loading, flying, swimming, character switch, co-op)
- [ ] Frustum/culling widened so the diorama isn't clipped around the edges
Exit: looking around is 1:1, world feels like a stable model, no forced motion anywhere.

### Stage 2 — Stereo
- [ ] Per-eye rendering from runtime view/projection (ladder: per-eye passes → dual passes; log any descent)
- [ ] Frames to headset via the fear-vr-style bridge (32-bit proxy ↔ 64-bit OpenXR host, shared memory)
- [ ] Shadows, reflections, water, bloom/post: no eye-locked artifacts
- [ ] Scale check: a minifig looks like a believable toy size at default scale
Exit: correct depth, no doubled post effects, comfortable at 72 Hz.

### Stage 3 — Input + simulator
- [ ] OpenXR action map; Frame controller defaults, Touch fallback, generic fallback (`config/bindings.json`)
- [ ] Present actions to the game as a virtual gamepad (hook XInput or the game's input read)
- [ ] Handedness: dominant/off-hand abstraction, **left default**, swap works end to end
- [ ] Haptics `pulse(hand, strength, duration)` (stud pickup, hit, spell)
- [ ] Desktop simulator (`src/sim/`) drives head + hands from keyboard/mouse
Exit: whole game playable on the controllers, either hand.

### Stage 4 — Comfort + table controls (seated)
- [ ] Recenter, seated height offset, table height/distance
- [ ] Follow modes: smooth follow / snap-to-room / manual; follow speed
- [ ] Vignette during fast table moves; fade on level transitions
- [ ] Respect play boundary; never draw over it
Exit: hours-long seated play without discomfort.

### Stage 5T — Table interaction
- [ ] Grab the world with one hand to drag, two hands to rotate/scale
- [ ] Reset table view; per-level remembered scale
Exit: the player can always get a good view of the action.

### Stage 6T — Wand pointer (optional, flag default off until tested)
- [ ] Point the off-hand at an object to target levitation/spells (feeds the game's targeting) — only if a target hook is found
Exit: works or is logged as dropped.

### Stage 8 — HUD, menus, cutscenes, audio
- [ ] UI inventory (hearts, studs, portraits, spell wheel, pause, hub menus, cheat entry, loading, level select) classified per the wizard table
- [ ] Hearts/studs anchored to the table edge or wrist; menus on a floating panel; loading on a virtual screen
- [ ] Cutscenes play on the table (default) or a virtual screen (option)
- [ ] Button prompts show Steam Frame buttons (text/glyph substitution)
- [ ] Audio listener follows the head
- [ ] Layout mode: grab/move/scale every UI element
Exit: everything readable, nothing at zero depth.

### Stage 9 — In-VR settings menu
- [ ] Opened by binding and (if possible) from the game's pause menu
- [ ] Every schema entry present, live apply, reset per section/all, profiles
Exit: no file editing ever needed.

### Stage 10 — Sweep and package
- [ ] Play the opening hour of Year 1 end to end; left- and right-handed
- [ ] Sim regression suite green; assertions clean
- [ ] `dist/` installer, README, uninstall; credits for fear-vr (MIT)
Exit: Phase 1 done.

## Phase 2 — First-person (later)
Head on the character, wand in the dominant hand, gesture casting, hands, IK. Plan after Phase 1 ships.
