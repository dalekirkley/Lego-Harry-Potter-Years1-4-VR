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

### BUG-001 — Stereo below 72 Hz, eye images softer than the headset's resolution
Severity: sev-3 (comfort/quality; not blocking)  Stage: 2  Status: open
Expected: a new stereo pair for every 72 Hz headset frame, at headset resolution.  Actual: 64–69 pairs/s, about 1 in 9 frames reused; 1920×1080 per eye.
Evidence: lhpvr.log `xr_bridge: per frame` (game ~2.2 ms, bridge ~4.6 ms readback wait); host perf_frame `game_fps=63.8 reused=34`.
Hypothesis: the GPU→system-memory readback of each eye is the bottleneck (classic D3D9 can't share GPU textures).
Fix: planned — upgrade the game's device to D3D9Ex for direct GPU sharing (Stage 9), then render eyes larger than the window.
Verified: —
