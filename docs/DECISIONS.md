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
Pinned reference: fear-vr commit `85b3af161f7f33e4d71fa4881e99699fa7ce9ecb` (2026-08-04), MIT ("Copyright (c) 2026 F.E.A.R. VR contributors"), cloned to `third_party/fear-vr/` (git-ignored, reference only). Its own deps: OpenXR-SDK (Apache-2.0), MinHook v1.3.4 (BSD-2-Clause), DirectXMath (MIT). Its d3d9 proxy lives in `src/proxy32/`, the 64-bit host in `src/host64/`, shared protocol in `src/common/protocol.h`. Its F.E.A.R.-specific code (gameclient_loader, melee, weapons) is not relevant to us.
Known cost: plain D3D9 (non-Ex) needs a CPU readback per eye per frame per fear-vr's notes; zero-copy only if the device is D3D9Ex. Investigate upgrading the game's device to D3D9Ex in the proxy (Stage 2).

### D-003 — Toolchain and SDK pins
Date: 2026-12-08  Stage: prerequisites
Chose: Git 2.56.1, CMake 4.4.4, VS 2022 Build Tools (MSVC, x86 + x64, Windows 11 SDK 22621) via winget; Khronos OpenXR-SDK `release-1.1.65` (commit `24a1f2b92d212501a2b1b8d30ffd53abf55fcfa8`, Apache-2.0) shallow-cloned to `third_party/openxr-sdk/` (git-ignored; re-fetch by tag).
Also: MinHook `v1.3.4` (commit `c3fcafdc10146beb5919319d0683e44e3c30d537`, BSD-2-Clause) in `third_party/minhook/` (git-ignored) for vtable hooks on the game's D3D9 device — same pin as fear-vr.
Why (toolchain): user approved installs. Newest OpenXR SDK rather than fear-vr's 1.1.59 pin — API-compatible, and we're not vendoring fear-vr's build.

### D-004 — Entry: d3d9.dll proxy in the game folder (rung 3)
Date: 2026-12-08  Stage: 0
Chose: our own `d3d9.dll` next to `LEGOHarryPotter.exe`; all 23 system exports forwarded (22 by jump stub, `Direct3DCreate9` intercepted). All start-up deferred out of DllMain to the first `Direct3DCreate9` call. Static CRT so nothing else is added to the game folder.
Rejected: rungs 1–2 (no official mod API or managed runtime exists for this engine); rung 4 general injector (unnecessary — the game loads d3d9.dll by name from its own folder).
Safety rails: passthrough on safe-mode file, `features.vr_enabled=false`, or unknown exe hash. Uninstall verified against stock hashes.
Bug found by the no-headset suite before any human test: a joinable `std::thread` (config watcher) at process exit → `std::terminate` → 0xC0000409 crash on every quit. Fixed by detaching the watcher; suite now fails any non-clean exit.

### D-005 — SteamStub DRM: work with the running game only, never strip it
Date: 2026-12-08  Stage: 1
Found: the exe's `.text` section is encrypted on disk (entropy 8.00) and the entry point is in a `.bind` section — Valve SteamStub. Steam decrypts the code in memory at launch. Static analysis of the shipped file therefore sees noise (Ghidra: no functions, no xrefs).
Chose: all code analysis happens at runtime from inside our mod (hooks, hardware watchpoints, register/stack capture), after Steam's own normal start-up. We do not run unpackers (e.g. Steamless), do not write a decrypted image to disk, and do not patch or bypass the DRM.
Why: the skill and project rules forbid defeating/evading DRM; this approach is equivalent to what the d3d9 proxy already does and keeps the game files stock.
Cost: no static decompilation — slower recon; hook points are found by observation and then located by code-byte signatures at runtime.

### D-006 — Developer test shortcuts: button injection + game-clock fast-forward
Date: 2026-12-08  Stage: 1
Problem: every in-game test sat through ~3 min of menus + the opening cutscene. Skipping was tried with gamepad Start, Back, A, B, held Start, and keyboard Enter — none skipped this cutscene, and no source online names a skip control.
Chose: two developer-only flags, both off by default. `dev.input_inject` (gamepad hook on xinput1_3; trigger file `lhpvr_press` plays a button script — works with the game window in the background; it is also the start of the Stage 3 controller path). `dev.fast_forward` + `dev.time_scale` (scales QueryPerformanceCounter/GetTickCount, hot-reloadable). `tools\dev_run.ps1` combines them: closed game → Leaky Cauldron gameplay in 38 s, hands-free, twice in a row.
Rails: never enabled for headset play (a scaled clock would also speed up head tracking); the dev script resets the speed to 1 once gameplay is reached; the user's save is only loaded, never written (checked: timestamp unchanged).
Bonus finding: BuildView's camera pattern tells game states apart — title ~11 calls/5 cameras, menus 16/7, loading 16/10, cutscene 14/7, gameplay 26/20 (HUD portraits add cameras). Candidate signal for real cutscene handling later (Stage 1/8).

### D-007 — Tabletop view: how the table is placed and moved (Stage 1)
Date: 2026-12-09  Stage: 1
Chose: the game's own camera keeps running (gameplay logic still uses it), but at `BuildView` every scene-camera pass is swapped for ours; HUD cameras are left alone. The table centre follows the active character (read from exe 0x00F1E02C) with smoothing (`table.follow_speed` 0.5 ≈ 0.2 s lag) and a 2 cm dead zone; if the character is more than 8 units away (teleport, level change, far character switch) the table jumps instead of gliding — a long glide would be forced motion. The table heading is locked; it's taken from the game camera only when the table is placed/jumps, so camera swings, shake and roll never reach the viewer. Scale 0.1 m per game unit (minifig ≈ 4 cm, like real LEGO). Until Stage 2 the viewer's head is a fixed preview pose (0.40 m back, 0.45 m up, looking at the table centre).
Also: the left stick is turned by (table heading − game camera heading) so "forward" means away from the viewer (`input.stick_table_relative`, gamepad only; the keyboard can't be turned this way — VR controllers come through the gamepad path in Stage 3).
Why: keeps the world a stable model (Stage 1 exit) with the least interference in game logic.
Open: the intro cutscene before the first gameplay frame has no character position, so it shows the game camera → Stage 8 (cutscenes on a screen). Wider headset field of view vs culling → Stage 2.

### D-008 — Two player requests from PLAYTEST-1: cutscene fast-forward, see Harry through walls/roofs
Date: 2026-12-09  Stage: 1 gate
Requested by the user after PLAYTEST-1 passed.
1. **Fast-forward cutscenes (player feature)** → Stage 3, flag `cutscene.fast_forward_hold` (default on). Hold a controller button during a cutscene to play it at ~4× speed; release to return to normal. Reuses the game-clock speed-up from D-006, but only while held *and* only while a cutscene is detected (signal: BuildView camera pattern, D-006 bonus finding; no active-character control). Head tracking is unaffected — it runs in the separate 64-bit VR host with its own clock, and the mod's own table smoothing will be switched to an unscaled clock. Known risk: speech audio may skip or pitch — logged if so.
2. **Fade walls and roofs that hide Harry** → Stage 4, flag `render.occlusion_fade` (default on). Hypothesis ladder, tried in order, each descent logged here:
   a. Does the game already have its own fade-when-blocking system we can drive with our head position? (assumed not — check first, it's cheapest)
   b. Roof cutaway: a D3D9 clip plane removes scene geometry above Harry's head + `table.cutaway_height_m`; ceilings and roofs disappear, floors and walls stay.
   c. Walls: per draw, test whether the object lies between the viewer's eyes and Harry; draw it see-through (fade over ~0.2 s, never a pop).
   d. Fallback: draw Harry's outline on top of any wall that hides him (a common "x-ray" silhouette).
Why Stage 4 and not sooner: the per-eye rendering in Stage 2 changes how each frame is drawn, so a fade built now would be rebuilt; both need only the flat preview to develop, so they don't cost headset time.

### D-009 — Stereo: fear-vr's 64-bit host + our own D3D9 bridge, alternate-eye frames
Date: 2026-12-09  Stage: 2
- **Host:** fear-vr's x64 OpenXR host, built unmodified (`host/CMakeLists.txt` → `lhpvr-host.exe`, /MD runtime), launched by the mod with `--exit-on-game-disconnect`. It talks to SteamVR (Q-006), paces at 72 Hz, uses STAGE space (LOCAL_FLOOR not offered), forces a symmetric FOV, and shows a flat screen in menus.
- **Bridge (`src/vr/xr_bridge.cpp`, flag `features.vr_enabled`):** protocol v6 shared memory. The game draws **alternate eyes** — left, then right for the same headset request (AFR). The camera hook puts each eye's camera into BuildView, and the lens is set through the camera FOV parameter (+0x40) and its aspect (+0x48), restored for other cameras.
- **Copy path:** classic D3D9 can't share textures. Each eye goes back buffer → GetRenderTargetData into system memory → a D3D9Ex helper device texture that aliases that memory (zero-copy) → UpdateSurface into a shared texture → READY.
- **Placement:** the table is placed 0.45 m in front of and 0.40 m below the head when gameplay starts. Recenter by holding both sticks in (L3+R3) for 0.5 s, or with the trigger file `lhpvr_recenter`. Monitor vsync is off while VR is on.
- **Performance (measured without a headset, 2026-12-09):** host 72 fps; game 64–69 pairs/s; 30–40 of every 300 headset frames show a reused image. That reuse is covered by SteamVR's rotation correction, but small judder is possible. Per frame: the game draws in ~2.2 ms, and the bridge waits ~4.6 ms for the picture to come back from the GPU. The bridge is the limit, not the game (the game alone runs ~135 frames/s).
- **Tried and kept off:** a worker thread that collects pictures in parallel (flag `vr.copy_worker`, default off). It needs a multithreaded device, which made the game itself slower (~7 ms/frame), so there was no net gain.
- **Fallback recorded (not silent):** eye images are 1920×1080 (the game window size), well below the headset's 2688×2880. The image is softer than native. Fix later in Stage 9 polish: render target upscale or a D3D9Ex device upgrade (true GPU sharing, removes the readback wait, likely reaches 72). Logged as BUG-001 (sev-3).
- Attribution: THIRD_PARTY_NOTICES.md.
### D-010 — Game motion blur switched off in the tabletop view
Date: 2026-12-09  Stage: 2 (after PLAYTEST-2)
The game blurs characters using last frame's camera (`prevView`). With alternate-eye stereo that is the other eye, which caused sideways smears (BUG-002). Options: (a) keep a per-eye camera history so blur stays correct, or (b) turn camera motion blur off. Chose (b): motion blur in VR smears whenever you move your head and is a known comfort problem, and (b) is a content-matched swap of one constant. The feature removal is deliberate, not a silent downgrade: flag `render.no_motion_blur` (default on) brings it back for anyone who wants it (with smears in stereo).

### D-011 — How cutscene fast-forward was built (D-008 item 1)
Date: 2026-12-09  Stage: 3
- Button: hold **A** (setting `cutscene.fast_forward_button`). A does nothing in cutscenes (D-006 tried it), and "hold A to skip" is a common convention.
- Detection: fast-forward only while the steady camera count is below 15 per frame. Gameplay shows HUD portraits (20+ cameras); the title, menus, loading and cutscenes use 5–10. Holding A in a menu also speeds up the menu animations, which is harmless.
- Clock: reuses the D-006 clock hooks, now installed when either `dev.fast_forward` or `cutscene.fast_forward_hold` is on. At ×1 the hooks just pass time through. The mod's own timing (table smoothing, recenter combo, trigger-file polling) moved to the real clock (`time_scale::RealQpc/RealTicks`). Head tracking runs in the separate host and is unaffected.
- Measured (no headset): the opening cutscene took 156 s at normal speed and 41 s holding A. Fast-forward switched off by itself when gameplay began. Holding A for 5 s in gameplay changed nothing.
- Risk to check in the headset: speech audio may skip or change pitch at ×4.

### D-012 — VR controllers act as a gamepad (Stage 3)
Date: 2026-12-12  Stage: 3
- **Source:** fear-vr's host already reads the controllers through OpenXR and publishes them every headset frame in the shared memory (`FearVrInputState`); it also accepts rumble requests. We reuse both unchanged. Controllers only report while the headset app is *focused* (worn, not in the SteamVR dashboard).
- **Bindings:** no `config/bindings.json`. The host suggests bindings for Touch, Index, WMR, Vive, simple and generic controllers; SteamVR maps the Steam Frame controllers onto those and offers its own per-app rebinding screen. Our layout lives in one place, `src/input/vr_gamepad.h`.
- **Layout (right-handed):** off-hand stick walks (left stick), dominant A/B = A/B, off-hand X/Y = X/Y, triggers = LT/RT, grips = LB/RB, menu = Start, stick clicks = L3/R3. **Left-handed (default)** mirrors all of it once (fear-vr `MirrorInputHandedness`): walk with the right stick, jump with the left controller's lower face button. Recommended default kept from setup (left-handed user); flipping is one setting or the in-VR combo (hold both grips + both triggers 2 s), not saved until the Stage 9 menu.
- **Merge:** a real gamepad, the controllers and developer scripts all feed pad 0 (buttons add up, the stick pushed furthest wins), then the table-relative stick turn applies, so every source walks "away from you".
- **Haptics:** the game's own gamepad rumble is forwarded (heavy motor → off-hand, light motor → dominant hand), refreshed every 50 ms while it lasts. We don't yet know which game events rumble; specific pulses (stud pickup, spells) need game hooks — revisit in Stage 8 if the game's own rumble is too sparse.
- **Desktop simulator (descent, logged):** the wizard's keyboard/mouse head-and-hands simulator would need a fake host. In the tabletop phase the hands are only buttons, so no-headset testing uses button scripts (`lhpvr_press`), the preview head and frame grabs instead. A real simulator comes with Stage 5T (grabbing the table), when hand positions matter.

### D-013 — Game graphics/vibration settings set through the game's own settings file; menu mode for controllers
Date: 2026-12-12  Stage: 3 (after PLAYTEST-3)
- **Depth of field and Vibration:** the game already has switches for both in `%APPDATA%\WB Games\LEGO® Harry Potter™\pcconfig.txt` (`DoFEnabled`, `Vibration`), read once at start-up — before our normal start-up on the first Direct3DCreate9. So the mod changes them from DllMain, with plain Windows file calls only (safe under the loader lock), and only when the process is LEGOHarryPotter.exe. Chosen over hooking the blur shader: zero rendering risk, the game's own code path. The untouched file is copied once to `pcconfig.txt.lhpvr-backup`; the player's own values live in `lhpvr-game-settings.txt` (game folder) and are put back when a flag is turned off, the mod is off, or safe mode is on. Flags: `render.no_depth_of_field`, `input.game_vibration` (both default on; take effect at the next game start).
- **Menu mode:** the mirrored left-handed layout put "confirm" under the left thumb only. Outside gameplay (camera count below 15, as in D-011) the off-hand face buttons now also act as A/B and either stick navigates (`input.menu_either_hand`, default on). Gameplay keeps the full mirrored layout so X/Y stay reachable.

### D-014 — Steam Frame controllers use their own OpenXR profile (host patch)
Date: 2026-12-12  Stage: 3 (after PLAYTEST-3b)
- **Problem:** SteamVR offered the Frame controllers to fear-vr's host only as a *generic controller*: two buttons per hand, no Menu/View (BUG-006). SteamVR's OpenXR runtime has `XR_VALVE_frame_controller_interaction` with `/interaction_profiles/valve/frame_controller` (found in its own files: left stick, d-pad, View, bumper; right stick, A/B/X/Y, Menu, bumper; triggers, grips).
- **Change to fear-vr (MIT), kept as a patch:** `host/patches/0001-steam-frame-controller-profile.patch`, applied automatically to the pinned checkout by `cmake/fearvr_patches.cmake` (both builds; the mod shares protocol.h). It enables the extension when offered, adds actions for X, Y, d-pad, View and bumpers, suggests the Frame profile (a path the runtime rejects is dropped and logged rather than losing the profile), and reports the new buttons as extra bits plus a `FEARVR_IF_FRAME_PROFILE` flag. The shared-memory layout is unchanged. This replaces D-009's "host unmodified".
- **Layout on Frame controllers** (`MapFrame` in `src/input/vr_gamepad.h`): labelled buttons always do what they say: A/B/X/Y, Menu = Start, View = Back. Right-handed is exactly an Xbox pad. Left-handed (default) swaps sticks, triggers, grips/bumpers and stick clicks, so you walk with the right stick, and the left d-pad becomes a second A/B/X/Y diamond (down A, right B, left X, up Y) under the free left thumb. Menu mode (D-013) isn't needed on Frame controllers and only applies to other controllers.
- **Motion blur:** after BUG-007, `render.no_motion_blur` also switches off the game's own `MotionBlurEnabled` (same pcconfig mechanism as D-013). The game's blur pass then never runs; the prevView swap (D-010) stays as a backup.

### D-015 — Stage 4 design: table controls, dollhouse cutaway, vignette, and what was not built
Date: 2026-12-12  Stage: 4
- **Table controls (PLAYTEST-3 requests):** hold the **left grip** (`table.adjust_button`); while held the game sees neither stick. Right stick up/down = table height (`table.height_offset_m`, ±0.5 m, 25 cm/s), right stick left/right = turn the model **in place around the table centre** (`table.turn_deg`, 30°/s, limited by `table.turn_limit_deg` = 45°), left stick up/down = game scale (`table.world_scale`, 0.03–0.5, 1.6×/s), right stick click = reset. Saved to lhpvr.ini on release; a haptic tick marks a limit. The turn spins the model, not the room placement, so it can never push the table outside the play area; the ±45° limit stays as asked. Recenter (L3+R3) re-places the table but keeps the player's height/turn/scale. No-headset test: trigger file `lhpvr_adjust`.
- **Walls and roofs (D-008 ladder):** (a) no game fade system found to reuse; **(b) built: dollhouse cutaway** — a D3D9 user clip plane at Harry's smoothed height + `render.cutaway_height` (1.0 game units, Harry = 0.42), applied only to depth-writing draws of the main camera's pass (detected by the game's current-view global matching the main view), so HUD portraits, shadow maps and full-screen effects are untouched. Frame grabs: roof beams gone, room open; cost unmeasurable (~1,300 draws/frame, game frame 1.4 ms). Rungs (c) per-wall fade and (d) outline only if PLAYTEST-4 shows Harry still hidden behind the remaining low walls. Known look: cut walls show their hollow inside.
- **Vignette:** the table slides at ~0.13 m/s when Harry runs (measured), so the vignette only starts above 0.15 m/s (catch-ups, long glides), full at 0.5 m/s. Drawn with Clear rectangles (pure device: we can't save/restore draw state), so it is a hard-edged oval.
- **Not built, with reasons (no silent downgrade):** follow mode "snap to room" — the smooth follow plus `table.follow_speed = 0` (table stays put) cover it until a playtest asks; fade on level transitions — the game already fades to black between levels and the flat-screen quad shows loading; "never draw over the play boundary" — SteamVR draws its own boundary over every app and the table sits within arm's reach of a seated player.
- **Tools:** dev runs now park the player's lhpvr.ini as lhpvr.ini.player; `tools\end_dev.ps1` restores it.

### D-016 — Cutaway removed; shader stutter halved by compiling shader pairs in parallel
Date: 2026-12-12  Stage: 4
- **Cutaway (D-008 rung b) rejected by the user**: "far too extreme and cuts off required visual info". Removed from the code (not just switched off) so its per-draw hooks cost nothing. Remaining rungs (c per-wall fade, d outline) only if a playtest shows Harry hidden for long.
- **Shader stutter, measured not guessed:** new `diagnostics.hitch_probe` (on by default, cheap) logs every frame >3× the usual length with d3dx compiles, shader/texture creation and the mod's own work inside it, plus a 10 s summary. Finding: compile stalls only happen the first time a material is met (the game's CachedShaders folder handles repeats).
- **Options measured on the 680 recorded shaders** (`tools/shader_bench`, `dev.shader_dump` — the recordings were deleted after use, never committed): d3dx9_41 with skip-validation / optimisation level 0 / no avoid-flow-control: no faster (12.5 ms median); skip-optimisation: 9.6 ms but 1.6× larger shaders, permanently cached — rejected; d3dcompiler_47: slower (13.5 ms). Parsing the ~80 KB generated source dominates.
- **Chosen: `render.shader_pair_precompile`.** Shaders always come as vertex-then-pixel pairs whose sources differ only in fixed declaration lines (70 line swaps predicted 167/170 held-out pairs exactly). The mod learns the swaps at runtime (kept in the game folder as lhpvr-shader-pairs.txt, generated locally, safe to delete), and on each vertex compile starts the predicted pixel compile on a worker thread; the result is used only if the game's pixel request is byte-identical, otherwise the game compiles as normal. d3dx9_41 is safe on two threads (680/680 identical). Result: 40% less compile stall, worst freeze ~3–5× shorter, identical cache output.
- **Not chosen:** fake/placeholder shaders while compiling in the background (wrong-looking frames, the game caches what we return); pre-building the whole game's cache (permutations unknowable without loading every level; would also mean shipping game-derived data).
- **VR pacing (BUG-001)** is the other half of the judder; needs the PLAYTEST-4 game log, now archived per session.

### D-017 — Judder: D3D9Ex moved up from Stage 9; view turns to the game camera at authored moments
Date: 2026-12-12. After PLAYTEST-4 ("judder was still bad"; "set the camera player view to match the natural camera whenever the player enters a new area or player agency is removed for non interactive events").
- **Judder cause (measured, BUG-001/008):** not the game - each eye cost ~4 ms of copying on the game thread (0.3 GPU drawing, 2.6 copy to system memory, 1.0 upload), so busy scenes missed 20–35% of headset frames. Tried and rejected (no gain, driver serialises): collect a frame later, stage on the GPU first, upload on a helper thread (`vr.upload_worker`, kept off as an experiment).
- **Chose:** `vr.d3d9ex` (default on, falls back to classic D3D9 on any failure). The proxy hands the game an IDirect3D9Ex object and creates its device with CreateDeviceEx; the shared eye textures live on the game's own device and StretchRect copies each eye GPU-to-GPU (fear-vr's DirectShared idea). D3D9Ex has no managed pool: `dev.ex_survey` counted ~2,500 managed textures and ~1,800 managed buffers, locked only while loading, so `ex_pools` gives them stand-ins (textures DEFAULT+DYNAMIC, buffers DEFAULT). Result: 0.34–0.37 ms per eye, game frame time unchanged, picture identical.
- **Known cost:** a mode change (resolution) needs every DEFAULT resource released, which the stand-ins prevent; a Reset to the same mode is skipped (an Ex device is never lost), a real mode change is logged. The game's Reset on quit already failed on classic D3D9 too. Turn `vr.d3d9ex` off if anything looks wrong.
- **View alignment (`table.align_to_game_camera`, default on):** the table heading snaps to the game camera's heading in one step, once that camera has been still for 0.25 s (or after 1.5 s), when: the table jumps to a new area; the game takes control (cutscene, menu, loading - steady camera count below 12) or gives it back; a cutscene camera cuts (≥25° or ≥4 units in one frame); a cutscene pan drifts ≥35° from the table. Never a smooth rotation (vection). Same "game has control" check now gates hold-A fast-forward: the dormitory hub has 14 cameras, so the old <15 rule could fast-forward gameplay.

### D-018 — Cutscenes always start from the default view; the player's own view is stored apart
Date: 2026-12-12. User: "every cutscene needs to reset camera to default and player viewer location should be stored separately to that information."
- **Chose:** `table.cutscene_default_view` (default on). While a story cutscene plays, the table uses the default height, turn and scale (plus the game-camera heading, D-017); the player's own height/turn/scale stay untouched in memory and in lhpvr.ini, and come back the moment the cutscene ends. Adjusting during a cutscene changes only that cutscene's view and is never saved; the next cutscene starts at the default again.
- **Cutscene test:** the per-frame camera pattern. Story cutscenes are 14 or 12 BuildView calls with 7 cameras; the pause menu (17/7), menus (16/7), loading (16/10) and the title (10-11/5) are not cutscenes, gameplay has 14+ cameras. Pure function `view_align::IsCutscenePattern`, unit-tested. Narrower than "the game has control" (D-017), so pausing does not jump the view to the default.
- **Also:** `diagnostics.crash_log` (default on) for BUG-010.

### D-019 — Cutscenes on a flat 16:9 screen; menus 16:9
Date: 2026-12-12. User: "cutscenes, etc, should be in 16:9 ratio"; chose the flat movie screen over keeping cutscenes on the table.
- The host's flat panel (menus, title, loading) was 2.4 x 1.8 m (4:3), squashing the game's 16:9 picture; now 2.4 x 1.35 m (host patch 0002-flat-panel-16x9).
- `table.cutscene_screen` (default on): during story cutscenes (D-018 pattern) the table view and headset lens are switched off, so the game draws its own cutscene camera and the picture goes to the 16:9 panel; the table returns when the cutscene ends. `table.cutscene_default_view` stays for when the screen is off.

### D-020 — Even game clock while the headset sets the pace
Date: 2026-12-12. Cause of BUG-010 (crash) and likely BUG-011 (ghosting).
- In 3D the game draws two frames per headset frame (alternate eyes), but the wait for the next headset frame sits in Present, so the game saw frame gaps of ~2 ms and ~12 ms. The game's physics and animation step by those gaps.
- `vr.even_frame_clock` (default on): the mod's clock hooks (QPC, GetTickCount) hide the wait. Each frame starts one average frame time after the last; while the game waits in Present the clock stands at the next frame's start (at most 50 ms, so nothing that waits for time can hang); lost time after a hitch is caught up at 0.5 ms per frame. Active in 3D and on the flat screen with `vr.flat_pace`; off when no headset sets the pace.
- Kept for developer tests: `dev.fake_headset` (the mod requests 3D frames itself, no SteamVR needed), `diagnostics.fall_log`, `diagnostics.input_log`, `table.debug_game_view`, `table.debug_main_only`, `tools/repro_bug010.ps1` + `docs/bug010_route.txt`.

### D-021 — Render resolution 4K + the game's edge AA; no TAA
Date: 2026-12-12. User: "very blocky ... would benefit from some antialiasing such as TAA".
- Each headset eye is 2216x2216; the game drew 1920x1080, so the picture was stretched ~2x in height. `vr.render_resolution` (game / 1440p / 4k / 5k, default 4k) sets the game's own ScreenWidth/ScreenHeight in pcconfig.txt (player's values restored when off). 16:9 kept so menus and the cutscene screen stay right. 4K measured at 144 game frames/s (game 4.1 ms + copy 2.9 ms of the 6.9 ms budget): no headroom for 5k at 144.
- `render.edge_aa` (default on): the game's own EdgeAAEnabled (single-frame edge smoothing). With 4K drawn for a 2216-wide eye this also supersamples ~1.7x across.
- TAA not done: it blends earlier frames, and with alternate-eye rendering the previous frame is the other eye, so it would smear the two eyes together; it is also what produces ghosting, which the user is already fighting. MSAA (the game's FSAA) left for later: the eye copy path assumes a non-multisampled back buffer.

### D-022 — See from the game camera while playing; events and pause on the screen; left stick walks
Date: 2026-12-13. User after PLAYTEST-4i: "Set the player camera to match the original game camera when playing the game" (chose option C: see from the game camera, not the table); "All cutscenes, including in level events where player agency is removed, should be displayed as a cinema style screen"; "Whenever returning to any in game menu, it should be presented as a cinema screen"; "The left analog stick should be player control, not the right".
- `play.view` (game_camera / table, default game_camera): while playing, the head sits at the game camera's position facing its heading, in stereo with full head tracking; head movement maps 1 m -> 1/`play.world_scale` game units (default 1.0; the game camera is ~2 units behind and ~0.9 up from the player). The horizon stays level (only the game camera's heading is used, not its downward tilt) for comfort. The tabletop stays available as `play.view = table` (Phase 1 design, D-001, is now an option rather than the default).
- `table.event_screen` (default on): the 16:9 screen also covers in-level events (game holds control - camera pattern below gameplay's - for 0.8 s; door/area-load dips are ~0.5 s) and the pause menu (Start pressed + control taken: at once). Measured on Claude's PC: pause -> screen in 0.1 s, back on resume.
- `input.left_stick_walks` (default on): the left controller stick always walks; the dominant-hand setting still mirrors buttons, triggers and grips.
- Comfort risk: in the game-camera view the game moves your viewpoint (camera follows Harry, turns at corners). Watched in PLAYTEST-4j; fallback is `play.view = table`.

### D-023 — Fade to black outside the game camera's view; portraits flat
Date: 2026-12-13. User after PLAYTEST-4k: "Can we make the walls/areas outside of the camera view fade to black"; "The portraits on the walls of the game should be flat".
- `play.outside_view_fade` (default on, game-camera view only): the headset host darkens each eye's picture outside the game camera's own view (its lens is narrow: ~38 deg tall, ~62 deg wide, measured from the game's projection 1.652/2.937), with a soft edge (`play.outside_view_fade_width`, 0.15) and an optional wider clear window (`play.outside_view_window`, 1.0 = exactly the game's view). Done in the host's eye shader (host patch 0003-outside-view-fade): the game uses a PURE D3D9 device, so the mod can't blend on the game side (the old vignette could only Clear rectangles). Per eye, the mod sends the eye->game-camera rotation and the lens tangents in the slot's camera record (flag FEARVR_GCF_LHPVR_FADE; no shared-layout change). Checked: shader compiles (fxc ps_4_0), host starts; the formula applied to a captured frame gives the expected window.
- Known cost: the hearts / stud counter are drawn flat at the picture's edges and get faded too. Shrinking them via the overlay cameras was tried and does not work (those cameras only draw the small 3D character portraits). Proper HUD placement belongs to the HUD stage.
- `render.portraits_flat` (default on): see BUG-015.

### D-024 — The fade window is set in VR, with the numbers on screen
Date: 2026-12-13. User after PLAYTEST-4l: "Make it adjustable, and show the values on screen as I adjust, and I will tell you the right value."
- In the game-camera view the table-adjust controls (hold the adjust grip + right stick) now set the fade: up/down = window size (`play.outside_view_window`, 1.0-5.0, x1.6 per second), left/right = edge softness (`play.outside_view_fade_width`, 0.02-1.0); stick click = back to defaults; letting go saves to lhpvr.ini. In the table view they still move the table.
- Readout: "WINDOW x.xx / EDGE x.xx" in yellow on black, above where the game camera looks, while adjusting and 3 s after. Drawn with Clear rectangles in a 5x7 pixel font (`src/render/osd.cpp`) because the game's device is PURE (no state of our own). Checked on a captured frame.
- Test hook: `lhpvr_adjust` file "fade <factor> <edge delta>".
- 2026-12-13, PLAYTEST-4m: the user picked WINDOW 2.5, EDGE 1.0; these are now the defaults (and what the stick click resets to).

### D-025 — "Return To Play Area", app name, snapshot button
Date: 2026-12-13. User after PLAYTEST-4n.
- `play.return_to_area` (on): when the head moves more than `play.area_radius_m` (0.35 m) sideways/forwards or `play.area_height_m` (0.30 m) up/down from where you recentred, the headset picture fades to black over the next 10 cm and shows "Return To Play Area", fixed ahead of you (same in both eyes, so it sits far away). Drawn by the host (patch 0004).
- Font: the user asked for the game's font. It lives packed inside GAME*.DAT; no loose font file exists, and reading it needs an unpacker for TT Games' archive format (a tool to install - asked first). Until then the host uses Palatino Linotype bold in the game's menu-blue with a dark outline.
- App name: the OpenXR application (what SteamVR shows) and its controller action set are now "LEGO Harry Potter: Years 1-4" (was "F.E.A.R. VR"); engine name lhpvr-host.
- Host patches now reset + reapply in order when the patch set changes (0003 and 0004 touch the same lines; cmake/fearvr_patches.cmake).
- Snapshot button: hold the adjust grip, click the left stick -> both eye pictures (lhpvr-logs\snap-*.bmp) and every camera of that moment in the log. For BUG-015 and BUG-018, which can't be reached from the save on Claude's PC.

### D-026 — "Return To Play Area" in the game's own font
Date: 2026-12-13. User: "Yes, find a way" (to using the game's font).
- No unpacker installed. Instead `dev.texture_dump` (off by default, local only) saved the textures the game fills at boot; texture #5, 512x512 DXT5, is the menu font (white letters with a dark border baked into the alpha). Its CRC-32 is 0x1A5DAC5A.
- At every start the mod watches 512x512 DXT5 textures as the game fills them (only while `play.return_to_area` is on); when the CRC matches, it decodes the 14 letters it needs (boxes measured from the dump, `src/render/game_font.cpp`), lays out "Return To Play Area", and writes `lhpvr-message.bmp` next to the game: letters from the colour, border from the alpha. The host (patch 0005) picks that file up within 2 s and uses it instead of the stand-in font.
- Nothing of the game's is in the repository or shipped: the picture is made on the player's PC from their own copy. Another build or language gives another CRC -> no file -> stand-in font (Palatino), logged by its absence of the "game_font: found" line. The 82 MB dump was deleted after use; the uninstaller removes lhpvr-message.bmp and any lhpvr-texdump\.
- Checked: the mod finds the font at boot and the picture matches the game's lettering. The host loading it is checked by reading only (it draws only with the headset awake).

## D-027 — Picture size from SteamVR, in-game supersampling, headset-fixed "Return To Play Area" (2026-12-13, after PLAYTEST-4o)
- **Picture size follows SteamVR** (`vr.render_resolution` = `steamvr`, new default; the fixed sizes stay as options). The headset program (host patch 0006) sizes each eye at SteamVR's recommended size (`xrEnumerateViewConfigurationViews`, which already includes SteamVR's own resolution slider) × `vr.supersampling`, and writes the recommendation to `lhpvr-eye-size.txt`. The mod reads it at the next start and sets the game's own picture height to recommended × supersampling, 16:9 wide.
- **Separate from the monitor (user, 2026-12-13: "I don't care about what the monitor shows, we need that separate anyway").** Full screen, the game only takes sizes the monitor lists (3936x2216 fell back to 3840x2160). Now, in VR with `steamvr` sizing, the device runs **windowed** (any back-buffer size is allowed), and the mod adds the headset size to the adapter's mode list (`IDirect3D9::GetAdapterModeCount`/`EnumAdapterModes`), once for each refresh rate. The game matches its `ScreenRefreshRate` too: a single added mode at the wrong rate was ignored. The mod also reports the desktop as at least that size (`GetAdapterDisplayMode`). Verified: 3936x2216 (SS 1.0) and 5904x3324 (SS 1.5); the menu and the in-game picture are whole in both eyes. The monitor just shows the window.
- **`vr.supersampling`** (0.5–2.5, default 1.0): set in lhpvr.ini, or in VR: hold the adjust grip in the game-camera view and push the **left stick** up/down (0.5 per second). It shows as `SS x.xx` under WINDOW/EDGE and saves with them. **The headset side applies live** (host patch 0007): the mod writes `lhpvr-ss.txt`, and the host rebuilds both eye swapchains within ~0.3 s (verified 2216 → 3324 → 1662 while running, frames kept flowing). **The game's own picture size applies at the next start.** It is fixed when the game creates its drawing surfaces, and resizing them behind the game's back is not safe. Test hook: `lhpvr_adjust` "ss <delta>".
- **"Return To Play Area" is now headset-fixed.** Before, it was painted into each eye's game picture in eye-angle space, so it didn't sit right in VR. Now host patch 0006 submits two extra OpenXR quad layers in VIEW space (fixed to the headset): a black layer (alpha = how far out you are) and the message (1.0 × 0.125 m at 1.5 m, about 37° wide, the game's own lettering). SteamVR's compositor draws them over the game, so both eyes agree and the message stays put wherever you look. Checked offline: a test host forcing the message on ran 300+ frames with both layers and no OpenXR errors. Not yet seen in the headset.
- **Sooner trigger:** `play.area_radius_m` 0.35 → 0.20 and `play.area_height_m` 0.30 → 0.20; full black 5 cm past the edge (was 10 cm). Test hook: `lhpvr_adjust` "away <0..1>" (5 seconds).
- **App name:** SteamVR has logged the new name ("LEGO Harry Potter: Years 1-4") for every start since 13:14. The dashboard kept "F.E.A.R. VR" because SteamVR has been running without a restart since 2026-12-12 21:26 and caches app names. Fix: restart SteamVR once. No code change.

## D-028 — FSR 3 / DLSS for antialiasing: findings (2026-12-13)
- **FSR 3.x** (AMD FidelityFX SDK) supports only DirectX 12 and Vulkan; custom backends were dropped. Our headset program is DirectX 11 and the game is DirectX 9. Not usable without a DX12 interop bridge. Rejected for now.
- **DLSS / DLAA** (NVIDIA, RTX 4090 qualifies) has a DirectX 11 path (NGX D3D11 / Streamline; only Frame Generation needs DX12). It needs per-pixel **motion vectors**, **depth** and a **jittered** camera for each frame. This 2010 DX9 game has no motion vectors. We would have to (1) jitter the game's projection each frame (we already own the camera), (2) read the game's depth buffer, (3) build camera-motion vectors from depth plus last frame's camera, (4) send colour, depth and vectors to the host, and (5) run one DLSS instance per eye. Moving characters would have no proper vectors, so they could smear or ghost. Several days of work with real risk. Licence: NVIDIA's DLSS SDK licence allows shipping its DLL with an app (to be checked before any release).
- **Recommendation:** first see what supersampling plus the game's edge AA (`render.edge_aa`) give you. Next cheapest step: a post-process AA (SMAA) in the host, which needs no motion vectors (about a day). Treat DLAA as an optional Stage-9 polish project.
- Sources: gpuopen.com FidelityFX SDK / FSR 3.1 pages; developer.nvidia.com DLSS and Streamline pages.

## D-029 — Message placed in the room; SteamVR name via the mod's own identity (2026-12-13, after PLAYTEST-4p)
- User: supersampling "works great"; play-area trigger good; "the text is still fixed, it needs to be headset aware and follow logical VR placement"; "App name is still wrong in Steam VR menu".
- **Message "tag-along"** (host patch 0008): the message is now a quad in the room (app space), not on your view. It appears 1.5 m in front of you at eye height, facing you. Within ±20° of where you look it stays put. Turn further and it glides back in front of you; it also follows your head's position smoothly. Each time it reappears, it starts where you look. The black fade stays on your view (it should cover everything). No head pose → falls back to view-fixed.
- **SteamVR name** (`vr.own_steamvr_identity`, default on): the headset program used to inherit the game's Steam app id, so SteamVR filed it under steam.app.21130. SteamVR has been running since 2026-12-12 21:26 and kept the first name it saw for that entry. Now the mod starts the headset program without SteamAppId/SteamGameId/SteamOverlayGameId. SteamVR then files it under its own key ("system.generated.openxr.lego harry potter: years 1-4.lhpvr-host.exe", verified in vrserver.txt), named from the OpenXR application name. Controller bindings are created fresh from the same suggested bindings.

## D-030 — Moving portraits drawn whole, at full size, in VR (2026-12-13, BUG-015)
**Context:** PLAYTEST-4k to 4p: the moving portraits' contents followed the head. Three camera fixes did nothing.
**Finding:** a portrait is a render-to-texture picture whose resolution and visible part the engine measures every frame from the current camera (0x981EA0/0x981AF0; picture object +0x20/+0x24 size, +0x40..+0x4C visible part). With an eye as the current camera those measurements are wrong and change with the head.
**Decision:** `render.portraits_steady` (default on): in VR, pictures that ask for 512x512 (the portraits) skip the measurement (the engine's own full-size path) and show the whole view of their camera. The flat game is untouched (only when a stereo eye is being drawn). Cost: each visible portrait draws 512x512 every frame (negligible at 144 frames/s on the RTX 4090).
**Rejected:** remapping the canvas shader to the flat screen (the canvas does not sample by screen position; it samples its picture's slot); per-eye screen rectangles (`render.portraits_eye_window`, kept off: partial).
**Risk:** another kind of 512x512 picture would also be drawn whole; none seen so far. Signature-checked; if the game code differs the flag logs "unavailable" and nothing changes.

## D-031 — Hard gate kept after Stage 4 (2026-12-13)
**Context:** CLAUDE.md set hard gates for Stages 0–4, then a revisit. Options offered: hard (stop and playtest after every stage), soft (build ahead, test in batches), or hard for 5T then soft.
**Decision (user):** "hard" — every remaining stage stops for a playtest before the next starts.
**Why:** Stage 5T moves the world by hand, the most comfort-sensitive stage left; problems are caught before later work builds on them.

## D-032 — No hand grabbing; the current view and stick controls stay (2026-12-13)
**Context:** Stage 5T planned grabbing the table with one or two hands.
**Decision (user):** "I think the current view and controls are actually the way ahead" — no hand grabbing. Table height, turn and scale stay on the adjust grip + sticks (Stage 4).
**Effect:** Stage 5T's grab item is dropped. Its exit ("the player can always get a good view") is met by the Stage 4 controls. Remaining small items (reset button, per-level remembered scale) await the user's choice.

## D-033 — Recentre is the reset; Stage 5T closed (2026-12-13)
**Context:** the user wanted a reset for headset drift. The recentre (both sticks held in for 0.5 s) already re-places the table in front of the head and keeps the user's height, turn and scale. A 2-second full reset to defaults was offered.
**Decision (user):** "Recentre is enough". No full reset and no per-level remembered scale. Stage 5T closed with nothing new built.

## D-034 — Stage 6T (wand pointer) skipped (2026-12-13)
**Decision (user):** "Skip it, start 8". Spells stay aimed the game's own way (stick and auto-target). Can return in Phase 2 with motion hands.

## D-035 — HUD panel follows the gaze; stutter goes first (2026-12-13)
**Decisions (user):** the Stage 8 HUD panel "Follows my gaze" (tag-along, like the play-area message). Before it: the movement stutter ("I think there is a more important thing to fix first").

## D-036 — Stutter fix: no 60 fps loading cap, textures staged in memory (2026-12-13)
**Context:** PLAYTEST-8a log + test-game measurements (BUGS BUG-008). The user: "I have a 4090, its not the gpu" - confirmed: the game itself was late.
**Decision:** two flags, both default on: `perf.no_loading_cap` skips the game's own 60 fps cap while it loads (0x966E70, build 660, signature-checked); `render.texture_staging` fills textures in a memory copy and sends them to the graphics card on the drawing thread (like the managed pool the game was written for). The 1 ms Windows timer was tried and dropped (no effect).
**Trade-off:** loading can take the main thread's CPU time instead of yielding it (modern CPUs have cores to spare); texture copies use address space like the original game's managed pool (paused above 1600 MB).


## D-037 — HUD panel: the game's 2D HUD drawn into its own picture (2026-12-13)
**Context:** Stage 8. Frame dumps (Leaky Cauldron, 2026-12-13): after the final picture is composed, the game draws its 2D HUD straight onto the back buffer with one family of small sprite shaders (constants `kTint`, `uvOffset01`, no camera). Hearts and character faces are 3D models with their own cameras, drawn earlier; the spell-target ring (BUG-018) is part of the 3D scene.
**Decision:** flag `hud.panel` (default on, live). In the headset view only: on left-eye frames the HUD sprite draws go into a shared 1920x1080 see-through picture (premultiplied alpha), on right-eye frames they are skipped; after each published eye pair the picture is handed to the headset program ("Local\\LegoHPVR_HUD"), which shows it as a quad in the room that follows the gaze (20 degrees sideways / 15 up-down dead zone, smooth catch-up, 1.4 m away, 1.3 m wide by default). Menus, cutscenes, loading and other flat-screen moments are unchanged. Host patch 0009.
**Trade-off:** the panel shows the game's whole screen layout, so elements sit where they were on the TV (corners and edges). Hearts and faces are not on it yet (3D, next step). The panel updates at 72/s (one HUD picture per eye pair).

## D-038 — VR Options inside the game's pause menu (2026-12-14)
**Request (user):** a "VR Options" entry added to the game's own pause menu list, same controls, opening a submenu with: supersampling amount, view box amount (`play.outside_view_window`), and free camera on/off (`play.view`: off = game_camera as now, on = table view with height/turn/scale adjustable).
**Plan:** first try a real entry in the game's list. Nothing is known yet about the game's menu code (the menu text is packed in GAME*.DAT; the exe is SteamStub-protected, so runtime-only analysis per D-005). Fallback if that proves impossible or unsafe: our own entry drawn directly under the game's list in the game's font, taking over the cursor when you move past the last item. The look is the same, but it's logged here as a fallback, not done silently.
Notes: supersampling applies to the headset at once, but the game's own picture size only at the next start (see vr.supersampling). This is a slice of Stage 9 started before the Stage 8 gate.
**Result (2026-12-14, PLAYTEST-9a passed in the headset):** a real entry, no fallback needed. "VR Options" sits in the game's own pause menu, just before Quit Game (`ui.vr_options`, default on). A opens rows drawn by the game's menu itself: Supersampling (left/right, 0.1 steps), View Box (left/right, 0.25 steps), Free Camera On/Off (left/right or A), Back (A; B also goes back). Values save to lhpvr.ini on Back. Free Camera = `play.view` table/game_camera. Tested on the test game: values change, save, Back/B return to the pause menu, Quit Game and Resume still work.

## D-039 — No first-person view, ever (2026-12-14)
**Decision (user):** "I don't think a first person view will ever work, lose that." Phase 2 (first-person: head on the character, wand hands, gesture casting, IK) is dropped, not deferred. Replaces the "revisit as Phase 2" notes in D-001 and the wand-pointer decision. Tabletop is the whole mod; after Stage 10 the work is polish and bugs only.

## D-053 — Publish 0.9.0 under the MIT License (2026-12-20)
**Decision (user):** publish on GitHub. The notes list the VR options and VR buttons only, not the game's own controls, and say: flawless on an RTX 4090, struggled over 0.5 supersampling on an AMD 395+ APU. MIT was Claude's suggestion, named before the user went ahead.

## D-052 — Stage 10 closed without a confirmed long playthrough (2026-12-20)
**Decision (user):** "Close it anyway".
**Context:** the user reported "installer works and the opening hour played fine", but this PC had no game session, mod log or new save after Claude's own test ended at 09:50. Told so, the user chose to close the stage.
**So not confirmed:** an hour from a new game, right-handed play, comfort over a long session. The version stays 0.9.0 and the tag is `stage-10-closed`, not `stage-10-pass`. PLAYTEST-10a can still be done any time.

## D-051 — Installer: a zip with two double-click scripts (2026-12-20)
**Decision (user):** "Build it" (installer first, then the opening-hour playthrough). Publishing a download needs a separate yes.
**Decision (Claude):** no installer program: `Install.cmd` / `Uninstall.cmd` start plain PowerShell scripts (`packaging/files`), which need nothing that Windows does not have. Version 0.9.0.
- Install finds the game through Steam's library list, refuses any exe but build 660 and any other mod's d3d9.dll, and copies two files. It only tells the player about a missing Visual C++ x64 runtime or another active OpenXR runtime; it never changes those.
- Uninstall asks first (only a clear yes counts), puts back the player's own pcconfig.txt values (the old `tools/uninstall.ps1` forgot them), and removes d3d9.dll (only if it is ours) and everything named lhpvr*.
- Not chosen: shipping Microsoft's runtime files next to the game (64-bit files beside a 32-bit game), or rebuilding the tested headset program without them.
**Checked 2026-12-20:** wrong folder, wrong version, other mod, fresh install, update, no answer, uninstall on a stand-in folder; on the real folder uninstall left all 10 game files matching the stock fingerprints, then install from the zip and a run to VR Options.
**Found:** the game itself stops while another window is in front (sleeps 10 ms at 00A3B83C; also 43 s on 2026-12-14). In the headset that looks like a freeze. In the guide; not changed.

## D-050 — Intros in 3D too; "3D Strength" row (2026-12-20)
**Decision (user):** the 3D Movie option also covers the game's intros, and the 3D strength must be adjustable.
**Facts:** the intros (studio logos, potions class scene) are drawn live by the game: 10-11 views / 5 cameras until the first main menu. The strength row was already there as "3D Movie Depth" but the log shows it was never used, so the name was not clear.
**Decision (Claude):** `camera_hook::InIntro` (until the first main menu; later 5-camera screens are loading screens). Intros have their own screen distance, `cutscene.screen_3d_intro_distance` = 0.36, because they are filmed 3-4 times closer: with 1.2 the logos stood 10-12 % of the width apart, now 3-4 %. Row renamed "3D Strength", steps of 0.1 from 0.1 to 1.5. No higher: far things would be wider apart than the eyes. Intros still do not fast-forward (D-047).
**Correction to D-048's measurements:** the script used then could not see shifts above 1.56 % of the width. Measured again, close-ups in normal cutscenes reach about 7 % (before the 1.7 % crop). Left as is: the user likes it, and 3D Strength lowers it.

## D-049 — Stage 9: player settings on two pages of VR Options (2026-12-19)
**Decision (user):** build the proposed list: 3D movie depth, HUD on/off, HUD distance, HUD size, main hand, Return To Play Area, reset to defaults. Developer and diagnostic settings stay in lhpvr.ini; no profiles.
**Decision (Claude):** two pages of seven lines (second page: "HUD And Controls"), because twelve lines on one page ran over the game's own score and item counters. Back or B goes page 2 -> page 1 -> pause menu. Reset asks "Press A Again To Reset"; moving off the line cancels. It resets every line of the menu, not the table's height, turn and size.
**Also changed:** a saved setting is used at once (before: up to 0.6 s later, when the file check saw it), and the file check can no longer read a half-written file. `hud.panel_distance`, `hud.panel_width` and `hud.panel_drop` apply live. The both-grips-and-triggers hand swap now saves `input.dominant_hand`.

## D-048 — Cutscenes as a 3D movie (2026-12-19)
**Request (user):** a VR menu choice: cutscenes on the flat screen as now, or like a 3D movie - still on a screen, but with real depth.
**Decision (Claude):** `cutscene.screen_3d` (default off), VR Options > "Cutscenes Flat / 3D Movie". While a story or in-level cutscene plays, each headset frame gets two game frames, drawn from the game's own camera moved sideways; both start from the same camera so camera moves add no false depth (except across a cut). The headset program shows each eye its own picture on the same 2.4 x 1.35 m screen and cuts 1.7 % off opposite edges (host patch 0012), which puts things `cutscene.screen_3d_distance` (1.2 game units) away at the screen and the far distance 4 cm apart, whatever the zoom. `cutscene.screen_3d_strength` scales it. Pause menu, menus and the loading cauldron stay flat. 3.0 units was tried first: Dumbledore's close-up came out about 60 cm from the face, so 1.2 (most of the scene behind the screen).
**Not checked:** the headset side (two pictures on the screen) - needs the headset.

## D-047 — Fast-forward every cutscene; cauldron told apart (2026-12-19)
**Request (user):** all cutscenes fast-forward, seen or not; only the intro, start menu and spinning cauldron do not.
**Decision (Claude):** replaces D-043's "gameplay seen once" with "the first main menu (16 views / 7 cameras) has shown". In-level cutscenes (8-9 cameras) count too. The cauldron draws 12 / 7 like a short cutscene but always follows the 10 / 5 loading screen (photographed); `view_align::CauldronTracker`, unit-tested.

## D-046 — Each ring picks its camera model from where the two eyes' lines meet (2026-12-16)
**Context:** PLAYTEST-8h: green (small, selected-object) ring right in the right eye, wrong in the left; blue ring right in both. The game finds the blue ring's screen spot with the previous frame's camera but the small ring's with the current frame's.
**Decision (Claude):** for every ring draw both lines of sight (previous-frame and this-frame camera) are worked out; where this eye's previous-frame line meets the other eye's (consecutive frames) votes: in front = previous-frame model, behind = this-frame model. No new flag (part of `render.target_ring_depth`). Also from this round: nearest probe hit of the last 200 ms; snapshots log the rings of that moment.

## D-045 — Cinema screen switches at once when the game takes control; fast-forward reads the controller itself (2026-12-16)
**Context:** user (PLAYTEST-8f): "Switch in and out of cinema screen mode faster when player agency is lost/regained". The flat screen waited for a steady camera pattern (30 frames) and then 0.8 s, to skip the 0.3-0.5 s dips at doors and area changes. Those dips draw 10 cameras; cutscenes, in-level events and menus draw 7 or fewer (user's log 2026-12-16).
**Decision (Claude):** within `table.event_screen`, 3 frames in a row at 7 cameras or fewer switch to the flat screen at once; the 0.8 s rule stays for the 10-camera dips. Leaving was already immediate once gameplay's camera count returns. Also: `cutscene.fast_forward_hold` reads the controller itself whenever the game has not read it for 100 ms (story cutscenes may not read the pad), so a held A is never missed.

## D-044 — Spell-target ring: line of sight rebuilt the way the game makes it (2026-12-15)
**Context:** PLAYTEST-8e item 8: the ring (and the green rings on targetable things) followed head movement. Measured with the pretend head: the game finds the target's screen spot with the previous frame's camera (in VR the other eye, headset lens) and draws the ring there in front of its own camera through its own narrower lens, so the game's ring moves when the head moves.
**Options:** (a) aim from the game camera through the ring - tried, still off by 2-4 degrees at 6-degree head turns; (b) undo the lens swap and the one-frame lag: ring -> screen spot with the game's lens -> direction from the previous frame's eye with the headset lens - fits 700 draws at 9 head poses within 0.33 degrees; (c) find the target object in game memory - exact but a long reverse-engineering job.
**Decision (Claude):** (b), inside `render.target_ring_depth`. Plus `render.target_ring_face_eye` (default on): rings are turned from facing the game camera to facing the eye. A ring track that stops turning for 3 frames is dropped (charge-meter pieces). Developer settings `dev.fake_head_yaw` / `dev.fake_head_pitch` turn the pretend head for these tests.
**Limits:** relies on the host sending symmetric eye views (it does) and on the game's lens fields (read live). The spell-charge meter is a fixed on-screen gauge and stays where the game draws it.

## D-043 — Hold-A fast-forward only in story cutscenes (2026-12-15)
**Decision (user):** "the cutscene speed up should not have effect in the opening intro, the spinning loading cauldron, or the main game menu." New flag `cutscene.fast_forward_story_only` (default on): fast-forward needs the story-cutscene camera pattern (12–15 views, 7 cameras) and gameplay seen once since the game started. Measured on Claude's PC: logos/title 10–11 views / 5 cameras, opening intro 12/7 (same as a cutscene, hence the gameplay-seen rule), menus 16/7, loading cauldron 16/10. A held A on the intro, menus and cauldron no longer turned fast-forward on (log: no "fast-forward ON" before control). Off = the old behaviour (any time the game holds control). The log now names each screen pattern as it changes.

## D-042 — Spell-target ring: recognised by its spin, depth measured on the GPU (2026-12-15)
**Context:** D-041 failed the headset check (PLAYTEST-8d: ring on a barrel still floated). The ring's distance from the camera varies (0.92–0.99), there are two rings, and scenery has no placement matrix to match.
**Decision (Claude):** same flag `render.target_ring_depth`. Recognise rings by steady spin (6 frames, 0.5–4 degrees a frame, one direction) instead of a fixed distance; follow each ring; measure the depth under its centre with occlusion queries (40 tiny invisible squares along the line, drawn with depth test only, just before the game clears depth for its HUD layer; read back the next time that eye is drawn). The world-object match stays as a fallback. Both eyes share one line of sight; when the other eye's data is stale (a hitch), the last known spacing between the eyes is used.
**Cost:** ~80 tiny draws per eye frame while a ring is up; a ring is left as the game drew it for its first 6 frames (~40 ms).

## D-041 — Spell-target ring moved to its target's depth by matching world objects (2026-12-14)
**Context:** BUG-018. The game draws the target ring as a HUD piece 0.917 in front of the camera; the two eyes' rings meet ~1.2 units out instead of at the target (~2.5).
**Options:** (a) find the game code that places the ring and read the target's position there - exact, but the ring's matrix is built on the stack inside the game's generic object-drawing path (stack trace 0x9AC346 ← 0x9B11D1 ← 0x976838 …), a long hunt; (b) take the depth from the depth buffer - D3D9 cannot read the game's depth surface; (c) in each headset frame, note where every world object is placed (their world matrices), and put the ring at the distance of the object on its line of sight.
**Decision (Claude, BUG-018 fix):** (c), flag `render.target_ring_depth` (default on). Only a flat square drawn with a HUD-layer matrix at 0.905–0.926 counts as the ring (the progress panel's pieces sit at 0.932–0.970). Both eyes use one shared line (between the eyes, through between their rings). If no object lines up when the ring appears, it is left as the game drew it; once found, the distance is held while the ring stays up.
**Limits:** a target whose own origin is more than 3 degrees off the ring's centre is not matched (ring stays as before until something lines up). Developer settings for the investigation: `dev.ring_log`, `dev.skip_shader`, `dev.skip_draw_from/to`, `dev.skip_fx` (Stage 10 removes them).

## D-040 — Grip adjustments in the game-camera view removed (2026-12-14)
**Decision (user):** the old adjust-grip readout (WINDOW / EDGE / SS) "needs to be removed" now that VR Options covers it. In the game-camera view the adjust grip no longer changes anything and shows no readout; only grip + left-stick click (snapshot) remains. In the free table view the grip still moves, turns and scales the table. Edge softness (`play.outside_view_fade_width`) is now only in lhpvr.ini.
