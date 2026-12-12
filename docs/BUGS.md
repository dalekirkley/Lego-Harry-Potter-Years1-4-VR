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

### BUG-005 — No controller rumble: the game's own Vibration option was off
Severity: sev-3  Stage: 3  Status: fixed, awaiting headset check (PLAYTEST-3b)  Reported: 2026-12-12 (found in logs)
Evidence: `pcconfig.txt` had `Vibration 0`; the log never showed a rumble request from the game.
Fix: the mod turns the game's Vibration option on at start-up (flag `input.game_vibration`, default on; the player's own value is kept and put back when the flag is off) — D-013.

### BUG-004 — VR controllers seemed to stop working after the intro
Severity: sev-2  Stage: 3  Status: fixed, awaiting headset check (PLAYTEST-3b)  Reported: 2026-12-12 (PLAYTEST-3)
Expected: menus and cutscenes respond to the controllers.  Actual: no response; user switched to the gamepad.
Evidence: host log: input focus held 18:30:15–18:34:33 and every press arrived; presses after the intro were all on the right controller (buttons 0x10/0x20 = right lower/upper), which the left-handed layout makes X/Y. The one left-lower press (A) at 18:29:58 did fast-forward (game log 10:29:58).
Hypothesis: layout confusion, not lost input — a right-hander's habit (right lower = confirm) lands on X in the mirrored layout.
Fix: menu mode (flag `input.menu_either_hand`, default on): outside gameplay, the lower button on either controller is A and the upper is B, and either stick navigates. The log now records when controllers stop reaching the game and why (`xinput_hook: VR controllers not reaching the game (...)`). Unit-tested.

### BUG-003 — Depth of field blurs parts of the table
Severity: sev-2 (visual comfort)  Stage: 3  Status: fixed, awaiting headset check (PLAYTEST-3b)  Reported: 2026-12-12 (PLAYTEST-3)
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
Verified: —
