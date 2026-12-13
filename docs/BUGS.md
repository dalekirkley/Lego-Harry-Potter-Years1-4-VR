# Bug log

Severity: 1 = crash, hard lock, or nausea · 2 = feature broken · 3 = wrong with a workaround · 4 = polish/perf note.
Bugs stay open until a playtest verifies the fix. Format:

```
### BUG-NNN — title
Status: open | Severity: | Stage: | Reported:
Repro:
Expected:  Actual:
Evidence:
Hypothesis:
Fix:
Verified:
```

### BUG-018 — Magic selection icon at the wrong depth
Severity: sev-2  Stage: 4  Status: open, waiting for a snapshot (PLAYTEST-4o)  Reported: 2026-12-13 (user, PLAYTEST-4n: "When selecting things to interact with using magic, the depth of the selection icon does not match the depth of the item")
Not identified on Claude's PC: holding X in the Leaky Cauldron showed glowing highlights near Harry, but which one is "the icon" and how far off it is needs the player's snapshot while targeting.

### BUG-017 — View-window numbers stuck on screen
Severity: sev-3  Stage: 4  Status: fixed  Found: 2026-12-13 by Claude
The readout's 3-second timer was a deadline compared as a signed number; on a PC running for more than 24.8 days it counted as never expired, so WINDOW/EDGE stayed on screen permanently. Now measured as elapsed time.

### BUG-016 — Crash at exe+51D5DF after pausing (headset input lost)
Severity: none  Stage: 4  Status: closed, not a bug - the user closed the game from SteamVR ("that was me forcing the game to close via steamVR")  Reported: 2026-12-13 (log of PLAYTEST-4l)
11:44:24 pause menu on the flat screen; 11:44:31 SteamVR stopped giving the game input (headset off or SteamVR menu); 11:44:40 access violation writing 0x410AC2F1 at exe+51D5DF (edx looks like a float 5.4, used as a pointer). A third different crash site (after 4FB409 and 254DDB). Not reproduced on Claude's PC. If it comes back, it gets its own investigation.

### BUG-015 — Hogwarts moving portraits show 3D depth inside the frame
Severity: sev-3  Stage: 4  Status: open - cause found 2026-12-13 (screen-placed portrait mini-set); fix designed, not built  Reported: 2026-12-13 (user, PLAYTEST-4k: "The portraits on the walls of the game should be flat, the image within should not have 3D depth")
Likely cause: the mod moved every camera the game uses with each eye; a camera painting a portrait into a texture then gave each eye a different picture inside the frame. Not reproduced on Claude's PC (the Slot 1 save is in the Leaky Cauldron, no moving portraits). Fix: only cameras aimed like the main camera follow the eyes; others stay exactly as the game made them and are logged once ("camera_hook: camera ... aimed away from the main camera"). PLAYTEST-4l: still moving ("should be completely independent of the rest of the game cameras, and never move beyond the initial game set value"). Second fix: a camera follows the eyes only if it is an exact copy of the main camera (same place and aim to 1 cm / 0.8 deg), and the main camera is now picked by matching last frame's main camera instead of "the first camera drawn" - a portrait camera drawn first could otherwise become the reference, and then the real view was treated as the stray one. Zeroed camera records are never followed. PLAYTEST-4m: "When I move my head in VR the portrait camera seems to be trying to track that"; "The portrait camera should NEVER move, regardless of what the player is looking at or doing". The mod no longer touched those cameras, so the game itself moves them from the view the mod hands it (which includes the head). Your log: entering the area after the 12:06 cutscene took the game from 5 to 8 cameras per frame, three of them placed off the map (x 24-30) = the portrait scenes. Third fix (`render.portraits_freeze`): every camera other than the main view and helpers aimed exactly like it is held at the first place and aim the game gives it; small moves are ignored, a jump over 3 units or a second unused means the camera was reused and it is held at the new value. The log reports every 10 s how far the game tried to move each held camera, which will confirm the cause. PLAYTEST-4n: "the animated portraits are still reacting to VR headset movement". The log shows the hold never engaged near a portrait and no held camera was ever moved by the game, so the portraits are NOT painted by a separate camera the game moves. Remaining candidates: drawn through one of the exact copies of the main camera that follow the eyes (the game makes 4 such copies per frame), or real 3D figures behind the frame glass. Next: a player snapshot in front of a portrait (grip + left stick click: both eye pictures + every camera of that moment). If the portraits are real 3D models instead, that log stays quiet and this needs another approach.
- 2026-12-13 PLAYTEST-4o: "portraits are still wrong, no change at all". Three camera fixes (`render.portraits_flat`, exact-copy rule, `render.portraits_freeze`) had no effect, so a separate camera is probably not the cause. **New lead:** the paintings are likely small 3D scenes built behind the frame (the user's first words: "the image within should not have 3D depth"). In stereo, with head tracking, a 3D scene behind a window shows real parallax: it "tracks" the head. No camera tweak can change that. A fix would have to flatten those draws onto the frame's plane as the game camera sees them (a planar projection from the game camera's position). That first needs (1) confirmation from a stereo snapshot at a portrait and (2) a way to pick out the portrait draws (likely stencil-masked). The 4o session took no snapshot. PLAYTEST-4p asks for one.
- 2026-12-13 PLAYTEST-4p: "Portraits STILL following VR headset movement". No snapshot again (log: adjust mode used for SS only). Shader survey: 580 of 615 vertex shaders read `worldCamPos` (per eye in VR), 37 read the screen image (`backBuffer_sampler`, `refraction_*`). Either could make a painting's contents follow the head. Needs one look at a real portrait to decide.
- 2026-12-13 **Cause found (Claude, offline):** the user's input log was replayed to their portrait room (Continue Story from the Leaky Cauldron; route in docs/portrait_route.txt). With the test head moved 15 cm left vs right (`dev.fake_head_x`), the portrait showed completely different content (dark blur vs a wizard in red robes), while the portrait's own camera 001AF340 (a separate mini-set at 0.01 0.17 14.36, lens 0.696) was identical in both. So the picture is not drawn from a moving camera; the frame shows the part of a full-screen render of the mini-set that falls where the frame is on screen (portal/stencil style). Eye screens differ from the flat game screen and move with the head, so a different part shows. Fix plan: per eye, remap the portrait camera's projection with a 3x3 screen homography (flat game screen -> eye screen, for the frame's distance), applied only to draws made with that camera. Confirm the portal/stencil step while building it.

### BUG-014 — Stick drifts / briefly disconnects in the game-camera view
Severity: sev-2  Stage: 4  Status: closed (PLAYTEST-4k: "stick feels right now")  Reported: 2026-12-13 (user, PLAYTEST-4j)
User: "there seems to be some disconnect/drift with the joystick control". Two causes in the log: (1) the stick was still turned by the old table heading plus the saved table turn (+34 deg), but in the game-camera view you face the game camera's heading - Harry walked off at an angle; fixed: no stick turning in `play.view = game_camera`. (2) the controller freshness check used GetTickCount, which the even game clock (D-020) holds back slightly - the mod sometimes judged the host silent and dropped the stick for a frame (dozens of "VR controllers not reaching the game" lines). Fixed: the clock hooks give the mod's own code real time; GetTickCount for the game never steps backwards.

### BUG-013 — Crash in the game's draw-list walk (exe+254DDB)
Severity: sev-1  Stage: 4  Status: guarded (`game.draw_list_guard`); no crash and the guard never fired in PLAYTEST-4k - watch  Reported: 2026-12-13 (user, PLAYTEST-4j, second run, 10:38:49)
Read of address 0x10 at exe+254DDB: the draw-list walk (exe+254D40, thiscall, 2 args) met a list node whose object pointer was null. Root cause not found (no fallen bodies logged; first seen in the new game-camera view). Guard: a fault in that walk skips the rest of that list for one frame and logs "draw_list_guard: ..."; the walk's current-object global (0xF54CE8) is put back. If the log shows the guard firing often, investigate what empties the entry.

### BUG-012 — Game slows down and the headset starves after pausing
Severity: sev-1 (comfort + playability)  Stage: 4  Status: closed (PLAYTEST-4k: no slowdown, 0 dropped in the logs)  Reported: 2026-12-13 (user, PLAYTEST-4j: "It also started to slow down, the FPS for lower and lower")
Switching to the flat screen between the two eyes of a headset frame left the left eye's picture slot claimed forever. Each pause (or event/cutscene switch) had a 50% chance to leak one; once none were left every eye was dropped, the game stopped waiting for the headset (~500 fps) and the headset got fewer and fewer new pictures (host game_fps 72 -> 40 -> 0). Fixed in xr_bridge: the half-drawn pair is given back on the switch, and a dropped left eye still waits for the next headset frame.

### BUG-011 — Ghosting in cutscenes on the flat screen
Severity: sev-3  Stage: 4  Status: fix built (second try); not mentioned in PLAYTEST-4i, re-check in PLAYTEST-4j  Reported: 2026-12-12 (user, PLAYTEST-4g)
Actual: "the cutscene that plays after you load the save has frame ghosting". Cause: `render.no_motion_blur` only acted while the table view was active; on the cutscene screen (D-019) the game's own motion blur came back. Fix: it now acts whenever the headset host is connected. Verify: PLAYTEST-4h step 2.

PLAYTEST-4h: the motion-blur change did nothing (0 replacements logged) and the user saw the intro ghost too; undone. Frame grabs of the cutscene on the monitor are sharp, so the ghosting is timing: the game's animation steps did not match the headset's even 72 Hz. Fix 2: `vr.even_frame_clock` also runs on the flat screen (D-020).

### BUG-010 — Game crashes in the second scene after the chest blocks the door
Severity: sev-1  Stage: 4  Status: closed (no crash in PLAYTEST-4i, 2026-12-13)  Reported: 2026-12-12 (user, PLAYTEST-4b)
Repro: Year 1, The Magic Begins: after the chest blocks the door, the next area. Crashed twice in the same spot (16:28:59 and 16:38:20).
Actual: the game closes. Windows: APPCRASH c0000005, faulting module unknown, i.e. the game jumped to an address that is not code (0xC3054956), the signature of calling through a broken or freed object.
Evidence: lhpvr-logs\game-20261212-162854.log and game-20261212-163811.log. Both times: ~6-10 s after a 0.3 s "game has control" moment at the loading pattern (16 views/10 cameras), steady frames until the end, no WARN/ERROR, no Reset, no ex_pools failure. The Windows crash report folder is admin-only. Memory use is the same with `vr.d3d9ex` on and off (~950 MB address space), so not out-of-memory. Could not reach the scene with injected input.
Hypothesis: new in this build was `vr.d3d9ex` + `ex_pools` (managed resources become DEFAULT/DYNAMIC stand-ins, new resources while loading the next area); second suspect the view-alignment turn (pure maths, unlikely to crash).
Fix so far: `diagnostics.crash_log` (default on) logs the exception, registers, owning modules and a rough call stack into lhpvr.log and writes a minidump to lhpvr-logs\ the next time it happens. If it crashes again the dump names the culprit; if the cause is ex_pools, fallback is `vr.d3d9ex = false` (judder returns) until fixed.
Update 2026-12-12 19:35 (third crash, recorder caught it): the game calls a virtual function on an object that was already freed (LEGOHarryPotter.exe+4EC54C, `call [vtable+0x44]` on `[this+0x10]`, from +4F400C; the "vtable" now points into heap data, entry 0x104). The owner object also holds NaN floats. This is a use-after-free in the game's own code, not in the mod's code. Same moment each time: 7-10 s after a 0.3 s loading pattern, in the level loaded from Slot 1 (the user's save). **Evidence it's `vr.d3d9ex`:** a 15:30 headset session with `vr.d3d9ex` off passed the same moment and ran 33 s more without a crash; all 3 crashes had it on. Ruled out: read-only locks of stand-ins (0 of ~300,000 locks), out of memory (1.1 GB free address space at this level), frame timing (same in both). Working theory: the Ex device changes when and how memory is reused, turning a game bug that is normally harmless into a crash. Lock counts are now logged every 10 s (`ex_pools:` lines).
Fix attempt 2026-12-12 (user chose to keep `vr.d3d9ex` on): an Ex device's Present (and TestCooperativeLevel) returns S_PRESENT_OCCLUDED (0x08760878) when the window is covered - confirmed by minimizing the window - which the mod passed straight to the game; a classic device never returns it, and a 2010 game may treat any non-D3D_OK as device lost. The game now gets D3D_OK for that code and S_PRESENT_MODE_CHANGED (logged as `Present returned ...`). Likely fix, unconfirmed: PLAYTEST-4d step 5.
PLAYTEST-4d: still crashed (20:03:35, same site, 67 s after the event; no "window covered" codes at all, so not that). Ruled out in a Slot 1 run: unlockable stand-ins (0) and failed locks (0). User: no crash without the mod, and "it only happens in the headset". The earlier `vr.d3d9ex` evidence was weak (the passing session ended 33 s after the event; crashes came up to 67 s after). Headset-only parts: the lens (writes the headset field of view and shape into every non-local game camera struct - persistent game memory, also used by the game's visibility test) and stereo pacing. The owner object holds NaNs. Test: PLAYTEST-4e with `vr.headset_lens = false`; camera_hook now logs any NaN view or lens. Side fix: tools/end_dev.ps1 deleted the player's lhpvr.ini when run twice; rebuilt from the session log and the script no longer touches a player file.
PLAYTEST-4e: crashed with the lens off (so not the lens); no NaN ever logged; no fast-forward near any crash; controller values clean. Code: exe+4F3FB0 is slot 4 of collision node class (vtable C85F9C): gets the world box of shape [this+0x10] (exe+4EC530, which calls shape vtable+0x44), updates the node, then tests its neighbours. The shape is deleted while the node still points at it.
Fix: `game.collision_guard` (default on) hooks exe+4F3FB0 (code bytes checked) and skips the update when the shape's vtable or its +0x44 method is not inside the exe image; logged as `collision_guard: skipped ...`. Never fired in normal Slot 1 play. Root cause (why only in the headset) still unknown; the log count will show how often it happens. PLAYTEST-4f.
PLAYTEST-4f: still crashed. The guard fired once (20:30:39.766) and the game crashed in the same second at another address (Windows: fault offset 0x1ee3e65a, module unknown) - the deleted object is referenced from several places, so the guard can't save it; the cure has to stop the early delete. The crash recorder missed this one (another crash filter had replaced ours): it now re-installs itself every 5 s. Next suspect: alternate-eye rendering moves the game camera between two spots every frame, so objects at the edge of view flicker seen/unseen at 144 Hz; LEGO games delete some objects when unseen. Test: PLAYTEST-4g with `vr.debug_same_eyes = true`.
PLAYTEST-4g: still crashed with both eyes from one spot (so not alternate-eye rendering). Guard fired again ~10 s after the 0.3 s event, then a crash the recorder didn't log (likely memory already damaged). Ruled out so far: vr.d3d9ex pool changes, Present codes, lens, alternate eyes, controller value ranges, fast-forward, NaN in camera. Next: reproduce on Claude's side - `diagnostics.input_log` records what the game is told (buttons, stick directions) so the user's route to the crash can be replayed (PLAYTEST-4h).
Verified:


**Root cause (2026-12-12, reproduced on Claude's PC):** `diagnostics.input_log` recorded the user's route (docs/bug010_route.txt); `tools/repro_bug010.ps1` replays it from Slot 1; `dev.fake_headset` makes the mod request 3D frames itself (headset asleep / SteamVR off). With 3D on, 6 of 7 runs crashed; table off: no crash. The crash site is the physics step (exe+4FB220, the loop at 4FB409) calling a body that was already deleted. `diagnostics.fall_log` showed bodies flung out of the level (one to z = -2401) before each crash. In 3D the game draws two frames per headset frame, ~2 ms then ~12 ms apart (the headset wait sits in Present). The game steps its physics by those gaps, and the uneven steps threw objects through floors; its clean-up of fallen objects then left a dangling body. The game camera vs table camera made no difference (both crashed, the early "no crash" runs were at 950 fps with the headset asleep). Ruled out on the way: restoring the game's view after drawing, replacing only the main camera, putting fallen bodies to sleep (the game clears the flag).
**Fix:** `vr.even_frame_clock` (D-020): while the headset sets the pace, every game frame starts exactly one average frame time after the last (3D: 6.83–7.05 ms measured, clock within 3 ms of real time). 5 of 5 replays clean, no deleted body left in a group, no flung objects. `game.collision_guard` stays as a safety net.
### BUG-009 — Dollhouse cutaway removes too much
Severity: sev-2  Stage: 4  Status: closed (feature removed)  Reported: 2026-12-12 (user, during PLAYTEST-4)
Actual: "far too extreme and cuts off required visual info".
Fix: the cutaway (render.occlusion_fade, render.cutaway_height) is removed from the mod entirely (D-016). Harry behind walls/roofs goes back to the D-008 ladder (per-wall fade or outline) only if playtests ask.

### BUG-008 — Stutter / uneven frame pacing in the headset
Severity: sev-2 (comfort)  Stage: 4  Status: open (shader part fixed, VR-pacing part tracked as BUG-001)  Reported: 2026-12-12 (user, during PLAYTEST-4)
Evidence:
- Shader compiles (new stutter probe, `diagnostics.hitch_probe`): the game compiles each new material's shaders from generated HLSL with d3dx9_41 on its render thread, 12 ms typical, up to 45 ms, in bursts of up to 18 (one 312 ms freeze). With an empty cache, reaching the Leaky Cauldron costs 680 compiles / 9.2 s. Results go to the game's CachedShaders folder, so each shader stalls only once per PC; the user's 12:00 headset session compiled nothing new.
- Same session, host log: 300-frame windows with 3–27% of headset frames reused (game_fps 51–72): the stereo pipeline's lack of headroom (BUG-001), not shaders. The game-side log of that session was overwritten (now archived, see fix).
Fix:
- `render.shader_pair_precompile` (D-016): each pixel shader is predicted from its vertex shader and compiled on a second core at the same time; used only on an exact match. Empty-cache runs: game held up by compiling 9.1–9.2 s → 5.5 s; worst freeze 307–310 ms → 59–106 ms; 335/335 cache files byte-identical to the game's own.
- Game logs are now kept: lhpvr-logs\game-<time>.log, newest 20.
Update 2026-12-12 (PLAYTEST-4): judder still bad. The game-side probe showed almost no game hitches (worst 25–40 ms, a handful per minute) and no shader compiles during the bad stretches: the judder was the headset hand-off (BUG-001), now fixed by `vr.d3d9ex`. (That session's game log was later deleted by `tools\dev_run.ps1`; it now archives instead, and the numbers above were taken before.)
Next: PLAYTEST-4b.

### BUG-007 — Smear beside the player right after landing a jump
Severity: sev-2  Stage: 3  Status: closed (no smear reported in PLAYTEST-3c)  Reported: 2026-12-12 (PLAYTEST-3b)
Hypothesis: BUG-002's fix swaps the game's previous-camera value only when it exactly matches last frame's view; landings move the camera in a way that doesn't match, so a frame of stereo motion blur slips through.
Fix: `render.no_motion_blur` now also sets the game's own `MotionBlurEnabled 0` in pcconfig.txt (D-013 mechanism). Measured (no headset): with the game's blur on, ~15 previous-camera uploads per frame; with it off, none — the blur pass no longer runs at all. The prevView swap stays as a second layer.

### BUG-006 — Start/Select (Menu/View) on the controllers do nothing
Severity: sev-2  Stage: 3  Status: closed (Menu, X/Y, d-pad arrived in PLAYTEST-3c; View not yet pressed)  Reported: 2026-12-12 (PLAYTEST-3b)
Evidence: host log: SteamVR picked `/interaction_profiles/khr/generic_controller` for both hands; that profile has no menu button in fear-vr's bindings and SteamVR maps it to only A, B/X on the right and d-pad down/left-right on the left. No menu or stick-click press arrived all session. Back (Select) was never mapped at all.
Fix: host patch `host/patches/0001-steam-frame-controller-profile.patch` (D-014): enables SteamVR's `XR_VALVE_frame_controller_interaction` and suggests `/interaction_profiles/valve/frame_controller` with every button; SteamVR now picks it for both hands (no-headset run, 26/26 bindings accepted). Menu = Start, View = Back. Unit-tested layout.

### BUG-005 — No controller rumble: the game's own Vibration option was off
Severity: sev-3  Stage: 3  Status: open  Reported: 2026-12-12 (found in logs)
Evidence: `pcconfig.txt` had `Vibration 0`; the log never showed a rumble request from the game.
Fix (partial): the mod turns the game's Vibration option on at start-up (flag `input.game_vibration`, default on; the player's own value is kept and put back when the flag is off) — D-013. The virtual gamepad now reports rumble motors and accepts rumble calls without a real pad.
Still: PLAYTEST-3b and no-headset runs (spells, actions, jumps) show the game never calls XInputSetState at all; the pause menu's Controller Options are keyboard keys only. Next: find which events (if any) rumble on PC, or add our own pulses for game events in Stage 8. The log now says when the game first sets rumble.

### BUG-004 — VR controllers seemed to stop working after the intro
Severity: sev-2  Stage: 3  Status: closed (no problem in PLAYTEST-3b; Frame profile now gives labelled buttons, BUG-006)  Reported: 2026-12-12 (PLAYTEST-3)
Expected: menus and cutscenes respond to the controllers.  Actual: no response; user switched to the gamepad.
Evidence: host log: input focus held 18:30:15–18:34:33 and every press arrived; presses after the intro were all on the right controller (buttons 0x10/0x20 = right lower/upper), which the left-handed layout makes X/Y. The one left-lower press (A) at 18:29:58 did fast-forward (game log 10:29:58).
Hypothesis: layout confusion, not lost input — a right-hander's habit (right lower = confirm) lands on X in the mirrored layout.
Fix: menu mode (flag `input.menu_either_hand`, default on): outside gameplay, the lower button on either controller is A and the upper is B, and either stick navigates. The log now records when controllers stop reaching the game and why (`xinput_hook: VR controllers not reaching the game (...)`). Unit-tested.

### BUG-003 — Depth of field blurs parts of the table
Severity: sev-2 (visual comfort)  Stage: 3  Status: closed (verified in PLAYTEST-3b)  Reported: 2026-12-12 (PLAYTEST-3)
Evidence: the game focuses on where its own camera would be, not on our tabletop view, so much of the model is out of focus.
Fix: the mod sets the game's own `DoFEnabled 0` in pcconfig.txt before the game reads it (flag `render.no_depth_of_field`, default on; D-013). Frame grabs at the same spot: sharpness about 2× higher in every part of the picture; chairs and cat crisp instead of soft.

### BUG-002 — Sideways smear beside moving characters in the headset
Severity: sev-2 (visual, possibly uncomfortable)  Stage: 2  Status: closed (verified in PLAYTEST-3)
Expected: characters look crisp in both eyes.  Actual: a horizontal smear / row of ghost copies beside characters (PLAYTEST-2, user).
Evidence: frame grabs: smear present with normal eyes, gone with `vr.debug_same_eyes`; recon dump: shader constant `prevView` (c64..c66) is offset ~0.62 game units sideways from `vs_view` = one eye-distance at table scale.
Hypothesis (confirmed): the game's motion blur uses the previous frame's camera; with alternate-eye frames that is the other eye, so every frame looks like a sideways camera jump.
Fix: `src/render/motion_blur.cpp` (flag `render.no_motion_blur`, default on): while the tabletop view is on, a prevView upload equal to last frame's main view is replaced with this frame's view → no camera motion blur. Frame grabs: crisp with the fix on, heavy smear with it switched off live.
Verified: in frame grabs 2026-12-09; in the headset 2026-12-12 (PLAYTEST-3: "Smearing is gone").

### BUG-001 — Stereo below 72 Hz, eye images softer than the headset's resolution
Severity: sev-3 (comfort/quality; not blocking)  Stage: 2  Status: open
Expected: a new stereo pair for every 72 Hz headset frame, at headset resolution.  Actual: 64–69 pairs/s, about 1 in 9 frames reused; 1920×1080 per eye.
Evidence: lhpvr.log `xr_bridge: per frame` (game ~2.2 ms, bridge ~4.6 ms readback wait); host perf_frame `game_fps=63.8 reused=34`.
Hypothesis: the GPU→system-memory readback of each eye is the bottleneck (classic D3D9 can't share GPU textures).
Fix: planned — upgrade the game's device to D3D9Ex for direct GPU sharing (Stage 9), then render eyes larger than the window.
Update 2026-12-12 (BUG-008): PLAYTEST-4 session host log shows 0 reused frames most of the time but bursts of 3–27% reused; this is the likely source of the judder the user felt. May need to move up from Stage 9.
Update 2026-12-12 (after PLAYTEST-4, user: "judder was still bad"): PLAYTEST-4 game log: the game itself ran smoothly (hitch probe: 0 hitches in 119 of 151 ten-second windows, no shader compiles in the bad stretches), but the host reused 20–35% of headset frames for minutes at a time (14:30–14:32, 14:37–14:39; game_fps 47–60). Measured split per eye (`dev.bridge_bench`): GPU still drawing 0.3 ms, copy to system memory 2.6 ms, upload to the shared texture 1.0 ms = ~4 ms on the game thread per eye, ~8 of the 13.9 ms per headset frame. Collecting the copy a frame later, staging it on the GPU first, or uploading on a helper thread (`vr.upload_worker`) gave no gain - the driver serialises the copies with the game's own work.
Fix: `vr.d3d9ex` (D-017, default on) makes the game's device D3D9Ex, so each eye is copied GPU-to-GPU straight into the texture shared with the host: 0.34–0.37 ms per eye in gameplay (windowed and fullscreen), game frame time unchanged, picture identical. Needs the headset check (PLAYTEST-4b). The eye resolution part (1920×1080) remains for Stage 9.
Verified: —
