# Phase plan

Mode: agentic
Gate: hard for every stage (kept after Stage 4, D-031)

## Status — LEGO Harry Potter 1–4 VR (Tabletop) — 2026-12-13
Mode: agentic | Gate: hard | Stage 10 of 10 (Stage 0 passed 2026-12-08, Stages 1–2 passed 2026-12-09, Stage 3 passed 2026-12-12, Stage 4 passed 2026-12-13, Stage 5T closed 2026-12-13, Stage 8 passed 2026-12-19, Stage 9 passed 2026-12-20, Stage 10 closed 2026-12-20 by the user without a confirmed long playthrough)

✅ Built and tested   Installer, uninstaller and guide (D-051; user: "installer works") · Intros as a 3D movie, 3D Strength row (D-050, PLAYTEST-9c) · Stage 9 settings rows in VR Options (D-049, PLAYTEST-9b) · Cinema screen speed, no flashes at doors (PLAYTEST-8j) · 3D movie cutscenes (`cutscene.screen_3d`, PLAYTEST-8j) · fast-forward in cutscenes (D-047, PLAYTEST-8j) · HUD panel that follows your gaze (PLAYTEST-8c) · VR Options in the pause menu (PLAYTEST-9a) · BUG-019 right-eye shake fixed · Return To Play Area message in the room, SteamVR app name (PLAYTEST-4q, D-029) · Moving portraits steady and sharp (PLAYTEST-4q, D-030) · Picture size from SteamVR + supersampling, play-area trigger (PLAYTEST-4p) · Return To Play Area fades and shows in the game's font (PLAYTEST-4o; now reworked) · View window adjustable in VR, your 2.5 / 1.0 now default (PLAYTEST-4m) · Fade to black outside the game camera's view (PLAYTEST-4l, too small: now adjustable) · Slowdown after pausing and stick drift fixed, vignette off (PLAYTEST-4k) · BUG-010 crash fixed, 4K + edge smoothing (PLAYTEST-4i) · Stage 0: mod loads, safety · Stage 1: tabletop view · Stage 2: stereo 3D, table in front of you · Stage 3: Steam Frame controllers as a gamepad (all buttons), hold A to fast-forward cutscenes, depth of field and motion blur off (PLAYTEST-3/3b/3c) · Stage 4 (PLAYTEST-4): table height/turn/scale in VR, cutaway removed
🔧 Built, not yet tested   Opening-hour playthrough from a new game, right-handed play (PLAYTEST-10a, no session found in the logs) · Spell-target ring at its target's depth, reworked (`render.target_ring_depth`, PLAYTEST-8e) · Hold-A fast-forward only in story cutscenes (`cutscene.fast_forward_story_only`, PLAYTEST-8e) · snapshot button (D-025) · In-level events and pause on the 16:9 screen, left stick walks (D-022; game-camera view itself confirmed in PLAYTEST-4j) · Judder fix: eye pictures go to the headset on the GPU (D3D9Ex, ~0.35 ms instead of ~4 ms per eye) · view turns to the game camera on new areas, cutscenes and camera cuts · hold-A fast-forward no longer triggers in the dormitory · cutscenes use the default view, your own view kept apart (D-018) · cutscenes on a flat 16:9 screen, menus 16:9 (D-019)
✅ Done   BUG-008 stutter fixed (user: "All stuttering, including cutscenes, is gone")
⬜ Not started   Table grabbing (5T) · wand pointer (6T) · hearts and character faces onto the HUD panel (they are 3D, see Stage 8) · moving the HUD panel with the adjust grip · in-VR settings · better antialiasing: SMAA in the headset program first, DLAA maybe later (D-028; FSR 3 needs DirectX 12, not possible here) · packaging
❌ Won't be done   First-person view, physics wand hands, full-body IK — dropped for good (D-039); tabletop is the only view
❓ Need from you   Before publishing: a licence for the mod's own code, and a yes before any download is published
🐞 Open bugs   BUG-018 (sev-2): magic selection icon — blue ring confirmed; green ring confirmed (PLAYTEST-8i). BUG-020 (sev-2): game crash, probably while quitting to Windows, open · BUG-013 (sev-1): crash in the game's drawing code — safety net, never fired since · BUG-011 (sev-3): cutscene ghosting — same even clock on the flat screen, needs your check  · BUG-008 (sev-2) + BUG-001 (sev-3): judder — fix built, needs your headset check · BUG-005 (sev-3): the game never asks for rumble — revisit in Stage 8
▶ Next   You: choose whether to publish 0.9.0 on GitHub, and under which licence.

---

## Phase 1 — Tabletop VR (this plan)
The world is shown as a living LEGO diorama in front of a seated player at true stereo depth, with full 6DoF head tracking. The game is played with the Steam Frame controllers acting as a gamepad. The "table" follows the active character smoothly and can be grabbed, moved, rotated and scaled by hand.

Stage mapping from the wizard template: Stages 5–7 (physics hands, weapons, IK) are replaced by Stage 5T (table interaction) and an optional Stage 6T (wand pointer). They will not come back (D-039).

### Prerequisites (before Stage 0)
- [x] Build tools: Git 2.56.1, CMake 4.4.4, VS 2022 Build Tools, OpenXR SDK 1.1.65, MinHook 1.3.4 (D-003)
- [x] Game launches flat once (by Claude, 2026-12-08); FSAA already 0; default 1024×768 fullscreen 120 Hz
- [x] Back up untouched game folder — exe copied + all file hashes in `backups/stock-buildid-660/` (2026-12-08). Saves backed up after PLAYTEST-0 (`tools\backup_saves.ps1`)
- [x] Steam: set the game to update only when launched (Q-007, done by you). Exe SHA-256 `6EE3DC4C…54B00`, buildid 660 — recorded
- [x] SteamVR works; active OpenXR runtime switched from Pimax to SteamVR (Q-006, done 2026-12-09; host check: SteamVR/OpenXR 2.19.6, RTX 4090)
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
#### Stage 1 brief
Goal: find the game's camera (view + projection) and the active character's position, and prove we can override the camera with a visible result.
Known (exe strings, 2026-12-08): shaders are HLSL compiled at runtime (d3dx9_41, `CachedShaders\`); uniforms bound by semantic: `vs_view` (MTXVIEW), `projection` (MTXPROJECTION), `viewProj`, `worldViewProj`, `worldView`, `prevView`, `vs_projection_params` (zNear, zFar…), `vs_frustum_params`. Register slots assigned at compile time → read from each shader's constant table (CTAB).
Unknowns: where the engine keeps its CPU-side camera (struct address, row/column layout); whether one write per frame before rendering is enough (or the engine recomputes from a "look-at" each frame); where the follow target (player position) lives.
Hypotheses: H1 the per-frame `vs_view` upload equals the engine's CPU view matrix (maybe transposed) → a memory scan for those 16 floats finds the camera struct. H2 the camera struct also stores position/target vectors from which the view is rebuilt each frame — then we override position/target, or patch after the rebuild.
Plan: recon flag (`diagnostics.recon`): CTAB parse on CreateVertexShader, shadow of VS constants, frame dump + memory scan on trigger files → analyse → override experiment (`camera.debug_offset`) → screenshot proof → then tabletop transform.
Verify: harness + unit tests (CTAB parser, matrix math); my own screenshots of the camera moving; PLAYTEST-1 (flat).
Risk: GPU-side-only override (rewriting constants) would leave culling/LOD on the game camera — only a fallback, logged if taken.
Flags: `diagnostics.recon` (default off), `render.force_windowed` (dev aid, default off), `features.camera_hook` (default on), `features.tabletop` (default on), `input.stick_table_relative` (default on), `table.*` (scale, follow speed, dead zone, preview pose), `camera.debug_raise` (test lift, default 0), dev-only `dev.input_inject`, `dev.fast_forward`, `dev.time_scale`, `dev.mem_scan` (D-006; `tools\dev_run.ps1` = closed game → gameplay in 38 s).
Result so far: H1 half-right — the shader constants led to the "current camera" globals, but those are copies; hardware watchpoints traced the real source to `BuildView` (exe 0x9368F0), which turns each camera's world matrix into a view. Hooking it moves the camera for rendering *and* culling (no GPU-only fallback needed). Details in TARGET_PROFILE.
- [x] Find the view + projection matrices — `BuildView` hook; camera visibly lifted with `camera.debug_raise` (2026-12-08)
- [x] Tell the main scene camera apart from the HUD's 3D cameras — HUD cameras are unrotated and near the origin; every other call in a frame is a pass of the one scene camera (checked in title, menus, loading, cutscene, gameplay) (2026-12-09)
- [x] Find the active character's position — world matrix at exe 0x00F1E02C, follows character switching (found with `dev.mem_scan`) (2026-12-09)
- [x] Define table space: anchor = smoothed character position (`table.follow_speed`, `table.follow_deadzone_m`; jumps instead of gliding on teleport/level change), `table.world_scale` 0.1 m/unit (minifig ≈ 4 cm), heading locked (taken from the game camera when the table is placed) (2026-12-09)
- [~] Replace the game's view with head pose in table space — done with a fixed preview head (`table.preview_*`) until Stage 2 supplies the real head; game camera swings/shake/roll never reach it. Pause menu checked. Cutscenes *before* the first gameplay frame (intro) still use the game camera — handled in Stage 8 (cutscene screen). Stick turned to table heading (`input.stick_table_relative`; gamepad only — keyboard stays game-camera-relative until Stage 3)
- [~] Culling: follows our camera, nothing clipped in the flat preview. The headset's wider view may need the frustum widened — moved to Stage 2 with the projection work
Exit: looking around is 1:1, world feels like a stable model, no forced motion anywhere.
Gate: PLAYTEST-1 passed 2026-12-09 (all 13 items). User requests filed as D-008 (cutscene fast-forward → Stage 3; wall/roof fade → Stage 4).

### Stage 2 — Stereo
- [x] Per-eye rendering from runtime view/projection — alternate-eye frames (left, right, left…), each with the headset eye pose and lens (D-009). Built; headset check in PLAYTEST-2
- [x] Frames to headset via fear-vr's 64-bit host (`lhpvr-host.exe`) + our bridge (`src/vr/xr_bridge.cpp`), flag `features.vr_enabled`; worker-thread copy `vr.copy_worker` (off). Verified without headset: host 72 fps, 64–69 pairs/s (BUG-001)
- [x] Shadows, reflections, water, bloom/post: fine in PLAYTEST-2, except the game's motion blur smearing characters sideways → off in VR (BUG-002, D-010, `render.no_motion_blur`)
- [x] Scale check: a minifig looks like a believable toy size at default scale (PLAYTEST-2)
- [x] Table placed 0.45 m in front of and 0.40 m below your head when play starts; recenter = hold both sticks in (L3+R3) for half a second
Exit: correct depth, no doubled post effects, comfortable at 72 Hz.
Gate: PLAYTEST-2 passed 2026-12-09 (all 14 items). Tagged `stage-2-pass`.

### Stage 3 — Input + simulator
- [~] OpenXR action map: fear-vr host actions with suggested bindings for Touch, Index, WMR, Vive, simple and generic controllers. SteamVR maps the Steam Frame controllers onto them and can rebind them in its own binding screen, so no `config/bindings.json` (D-012). Headset check in PLAYTEST-3
- [~] Virtual gamepad: controller state from the host → pad 0 in the XInput hook, merged with a real pad and test scripts (`src/input/vr_gamepad.h`, flag `input.vr_controllers`). Pad 0 stays connected once controllers were seen. Unit-tested; headset check in PLAYTEST-3
- [~] Handedness: `input.dominant_hand` (left default) mirrors every binding once (fear-vr MirrorInputHandedness). In-VR swap: hold both grips + both triggers for 2 s (`input.swap_hands_combo`, not saved yet). Unit-tested both ways
- [~] Haptics: `xr_bridge::Haptic(hands, strength, seconds)`; the game's own gamepad rumble is forwarded to the controllers (heavy motor → off-hand, light → dominant; `input.vr_rumble`). Which events rumble is up to the game. Headset check in PLAYTEST-3
- [~] Desktop simulator → replaced for Phase 1 (D-012): no-headset tests use button scripts (`lhpvr_press`), the fixed preview head and frame grabs; a head/hand simulator comes with Stage 5T, when hand positions matter
- [~] Hold a button to fast-forward cutscenes: hold **A** (`cutscene.fast_forward_button`) → game clock ×4 (`cutscene.fast_forward_speed`) only while held and only outside gameplay (fewer than 15 cameras per frame = HUD hidden); flag `cutscene.fast_forward_hold`. Opening cutscene 156 s → 41 s; holding A in gameplay does nothing extra. Built; headset check in PLAYTEST-3
- [~] Menu mode (BUG-004): outside gameplay the lower button on either controller is A, the upper is B, either stick navigates (`input.menu_either_hand`). Unit-tested
- [~] Game settings for VR (D-013): depth of field off (`render.no_depth_of_field`, BUG-003, frame grabs ~2× sharper), game Vibration option on (`input.game_vibration`, BUG-005)
Exit: whole game playable on the controllers, either hand.
- [~] Steam Frame controllers' own profile (D-014, BUG-006): all buttons, labelled layout, View = Back, Menu = Start; host patch in `host/patches/`
- [~] Game motion blur off at the source (`MotionBlurEnabled 0`, BUG-007)
Gate: PLAYTEST-3c passed 2026-12-12. Tagged stage-3-pass. Hand swap, recenter and View carried into PLAYTEST-4.
PLAYTEST-3b (2026-12-12): depth of field and menus OK; not passed — landing smear, no Start/Select. Re-test: PLAYTEST-3c.
PLAYTEST-3 (2026-12-12): smear fix verified; not passed — controllers were mapped confusingly in menus, depth of field blurred, rumble was off in the game. Re-test: PLAYTEST-3b.

### Stage 4 — Comfort + table controls (seated)
- [~] Recenter (L3+R3, keeps your height/turn/scale), table placed 0.4 m ahead / 0.45 m below the head (`table.preview_*`)
- [x] **Eye height in VR**: hold left grip + right stick up/down (`table.height_offset_m`), saved (D-015)
- [x] **Small table turn**: hold left grip + right stick left/right, model turns in place, ±45° (`table.turn_deg`, `table.turn_limit_deg`), saved
- [x] **Game scale in VR**: hold left grip + left stick up/down (`table.world_scale`), saved; right stick click resets all three
- [~] Follow: smooth follow with `table.follow_speed` (0 = table stays put). "Snap to room" mode not built (D-015)
- [~] Vignette while the table slides faster than Harry runs (`comfort.vignette`, `comfort.vignette_strength`). Level transitions: the game's own fade (D-015)
- [x] Play boundary: SteamVR draws its own; table within arm's reach (D-015)
- [x] ~~Dollhouse cutaway~~ — removed at the user's request (too extreme, hid needed information; D-016). Per-wall fade/outline (D-008 c/d) only if a playtest asks
- [~] Less shader-compile stutter: pixel shaders compile on a second core alongside their vertex shaders (`render.shader_pair_precompile`, D-016); stutter probe in the log (`diagnostics.hitch_probe`); game logs archived in lhpvr-logs
- [~] **Judder fix**: eye pictures copied GPU-to-GPU on a D3D9Ex game device (`vr.d3d9ex`, D-017; BUG-001/008), ~0.35 ms instead of ~4 ms per eye
- [~] **View follows the game camera** at new areas, cutscene start/end and camera cuts, one step after the camera settles (`table.align_to_game_camera`, D-017)
- [~] **Cutscenes start from the default view**; your own height/turn/scale are stored apart and come back after (`table.cutscene_default_view`, D-018)
Exit: hours-long seated play without discomfort; Harry is never hidden behind a wall or roof for more than a moment.

### Stage 5T — Table interaction
- [x] ~~Grab the world with one hand to drag, two hands to rotate/scale~~ dropped (D-032): the adjust grip + sticks from Stage 4 stay
- [x] Reset table view = the existing recentre (both sticks held in 0.5 s); no full reset or per-level scale (D-033)
Exit: the player can always get a good view of the action.
Gate: closed 2026-12-13 with nothing new built (D-032, D-033); no playtest needed.

### Stage 6T — Wand pointer (optional, flag default off until tested)
- [x] ~~Point the off-hand at an object to target levitation/spells~~ skipped by the user (D-034)
Exit: works or is logged as dropped.

### Stage 8 — HUD, menus, cutscenes, audio
Brief (2026-12-13). What exists already and what is left:
- [x] Cutscenes: flat 16:9 screen with the game's own camera (D-019, tested). Kept as is.
- [x] Cutscenes as a 3D movie on that screen, chosen in VR Options (`cutscene.screen_3d`, D-048) - user, 2026-12-19: "3D movie works"
- [x] Menus, pause, loading, in-level events: the same 16:9 screen (D-019/D-022). Kept as is.
- [~] **In-play HUD** (hearts, studs, character faces, spell icons, "Press Start" for player 2). Built 2026-12-13 (D-037): the game's 2D HUD (one sprite shader family: studs, counters, prompts, text) is drawn into its own picture on left-eye frames, skipped on right-eye frames, and shown by the headset program as a panel that follows your gaze. Hearts and character faces are small 3D models with their own cameras (TARGET_PROFILE), so they are not on the panel yet - next, after PLAYTEST-8c. Before: today the game paints it at the edges of each eye's picture: the same spot in both eyes (so it looks infinitely far away), stuck to your head, and partly cut off at the lens edge. Plan: catch the HUD drawing in its own picture and show it on a panel in the room (placement: user's choice, see below). Flag `hud.panel`.
- [~] **BUG-018** magic selection icon at the wrong depth: the game draws the ring as a HUD piece just in front of the camera; `render.target_ring_depth` (D-041) puts it at its target's depth. Fixed on Claude's PC 2026-12-14; headset check PLAYTEST-8d.
- [ ] **Button prompts**: the game shows Xbox A/B/X/Y pictures. The Steam Frame's right controller has the same A/B/X/Y letters, so no substitution unless the user finds a mismatch (Start/Back = Menu/View).
- [ ] **Audio**: the game's sound follows the game camera, which the table centres on. Head-following sound suits first-person; for a tabletop it would make the miniature sound oddly placed. Kept as the game's own, unless the user asks.
- [ ] **Layout**: no hand grabbing (D-032): the HUD panel is moved with the adjust grip + sticks, like the table. For now: distance, width and height in settings (`hud.panel_distance`, `hud.panel_width`, `hud.panel_drop`); the grip comes if PLAYTEST-8c shows it is needed.
Exit: everything readable, nothing at zero depth (HUD on a panel at a real distance), PLAYTEST-8 passes.
**Closed 2026-12-19** (PLAYTEST-8j, user: "Both fine"). Carried over, not done: hearts and character faces on the HUD panel, moving the panel with the grip, rumble (BUG-005).

### Stage 9 — In-VR settings menu
Built 2026-12-19 (user: "Build it", D-049), passed PLAYTEST-9b 2026-12-20 ("Everything else is great") with two changes asked for: D-050, PLAYTEST-9c. VR Options already had Supersampling, View Box, Free Camera, Cutscenes. Added the player-facing settings only (developer and diagnostic ones stay in lhpvr.ini): 3D movie depth, HUD on/off, HUD distance, HUD size, main hand, Return To Play Area on/off, Reset to defaults.
- [x] Opened from the game's pause menu (PLAYTEST-9a)
- [x] Every player-facing setting present, live apply, reset all (PLAYTEST-9b). Not built: developer settings in VR, profiles (D-049)
Exit: no file editing ever needed. **Closed 2026-12-20** (PLAYTEST-9c).

### Stage 10 — Sweep and package
- [ ] Play the opening hour of Year 1 end to end; left- and right-handed - not confirmed (D-052)
- [ ] Sim regression suite green; assertions clean
- [x] Installer, guide, uninstaller, credits: `tools/package.ps1` makes `dist/LegoHarryPotterVR-<version>.zip` (D-051). Not published.
Exit: Phase 1 done. **Closed 2026-12-20 by the user** (D-052), version stays 0.9.0.

## Phase 2 — First-person: dropped (D-039)
The user does not think a first-person view will work for this game. No Phase 2 is planned; tabletop is the whole mod.
