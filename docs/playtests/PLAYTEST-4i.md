# PLAYTEST-4i — Crash fix (even game clock), ghosting, sharper picture

**Time:** about 10–15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Crash (BUG-010), fix.** Found and reproduced on Claude's PC with your recorded route. In 3D the game drew two frames per headset frame, about 2 ms and 12 ms apart. Its physics uses those gaps, so the uneven steps threw objects through the floors. The game then deleted them and tripped over its own clean-up. The mod now gives the game an evenly ticking clock while the headset sets the pace (`vr.even_frame_clock`): every 3D frame is 6.9 ms apart. Before the fix the route crashed in 6 of 7 runs; with it, 5 of 5 ran clean.
- **Sharper picture (your request).** Each eye is 2216×2216 pixels, but the game drew 1920×1080, stretched about 2× in height. That was the blockiness. It now draws at 3840×2160 (`vr.render_resolution = 4k`) and uses the game's own edge smoothing (`render.edge_aa`). Holds 144 frames/s on Claude's PC, but uses the full frame budget: if you notice stutter, tell me and I'll switch to `1440p`.
- **Ghosting (BUG-011).** The game's own frames have no double images, so the ghosting comes from timing. The same even clock now also runs on the flat cutscene screen, so each headset frame gets exactly one even step of animation. The motion-blur change from last time is undone.

**Already checked by Claude without you:** the game draws at 3840×2160 at 144 frames/s; the crash route replayed 6 times with no crash; even frame steps confirmed in the log; 112 unit checks and the 7 safety scenarios pass; your table settings (saved by you last session) and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, watch the intro | Smooth, no ghosting | |
| 2 | Load **Slot 1**, watch the cutscene after loading | Smooth, no ghosting / double images | |
| 3 | Play past the chest/door spot the way you always do, and keep playing a few minutes | No crash | |
| 4 | While playing, move around and look at moving things | Motion looks smooth; game speed feels normal (not fast or slow) | |
| 5 | Look closely at edges and small details (bricks, railings, text) | Much sharper than before, edges less jagged | |

Then tell me "done" and anything that looked off.

## Result (2026-12-13)
User: "done, no crash, much sharper". Items 3 and 5 pass; ghosting (1, 2) not mentioned, re-checked in PLAYTEST-4j. Follow-up requests: see your view from the game camera while playing (option C), cinema screen for in-level events and the pause menu, left stick walks (D-022).
