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

### BUG-002 — Sideways smear beside moving characters in the headset
Severity: sev-2 (visual, possibly uncomfortable)  Stage: 2  Status: fixed, awaiting headset check (PLAYTEST-3)
Expected: characters look crisp in both eyes.  Actual: a horizontal smear / row of ghost copies beside characters (PLAYTEST-2, user).
Evidence: frame grabs: smear present with normal eyes, gone with `vr.debug_same_eyes`; recon dump: shader constant `prevView` (c64..c66) is offset ~0.62 game units sideways from `vs_view` = one eye-distance at table scale.
Hypothesis (confirmed): the game's motion blur uses the previous frame's camera; with alternate-eye frames that is the other eye, so every frame looks like a sideways camera jump.
Fix: `src/render/motion_blur.cpp` (flag `render.no_motion_blur`, default on): while the tabletop view is on, a prevView upload equal to last frame's main view is replaced with this frame's view → no camera motion blur. Frame grabs: crisp with the fix on, heavy smear with it switched off live.
Verified: in frame grabs 2026-12-09; headset check pending.

### BUG-001 — Stereo below 72 Hz, eye images softer than the headset's resolution
Severity: sev-3 (comfort/quality; not blocking)  Stage: 2  Status: open
Expected: a new stereo pair for every 72 Hz headset frame, at headset resolution.  Actual: 64–69 pairs/s, about 1 in 9 frames reused; 1920×1080 per eye.
Evidence: lhpvr.log `xr_bridge: per frame` (game ~2.2 ms, bridge ~4.6 ms readback wait); host perf_frame `game_fps=63.8 reused=34`.
Hypothesis: the GPU→system-memory readback of each eye is the bottleneck (classic D3D9 can't share GPU textures).
Fix: planned — upgrade the game's device to D3D9Ex for direct GPU sharing (Stage 9), then render eyes larger than the window.
Verified: —
