# PLAYTEST-4k — Slowdown, stick drift and crash fixes; no vignette

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Slowdown (BUG-012), fix.** Each time the view switched to the flat screen (pause, events) halfway through a headset frame, one picture buffer was never given back. After a few pauses there were none left: the game raced at ~500 frames/s while the headset got fewer and fewer pictures. Now the buffer is given back. On Claude's PC: 20 pauses in a row, nothing dropped, back to 144 frames/s.
- **Stick drift (BUG-014), fix.** The stick was still being turned to match the old table's direction plus your saved table turn (34°), so Harry walked off at an angle. Also, the mod sometimes wrongly thought the controllers had gone quiet and dropped the stick for a moment. Both fixed.
- **Crash (BUG-013), safety net.** Your second run crashed in the game's own drawing code (an empty entry in its list of things to draw). If that happens again, the mod skips that list for one frame (something may flicker once) and writes it in the log instead of the game closing.
- **Vignette** (darkened edges) is off.

**Already checked by Claude without you:** Slot 1 loads; 20 pause/resume cycles with no slowdown; 2 minutes of walking at a steady 144 frames/s; 114 unit checks and the 7 safety scenarios pass; your settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, watch the intro | Smooth, no ghosting | |
| 2 | Load **Slot 1**, watch any cutscene | On the flat screen, smooth, no ghosting | |
| 3 | Walk with the left stick: push straight forward | Harry walks straight into the screen, the way you push | |
| 4 | Walk in circles and zig-zags for a minute | The stick never cuts out or lags | |
| 5 | Pause and resume about 10 times | Pause menu on the flat screen; game stays smooth afterwards | |
| 6 | Play for 10+ minutes, including in-level events | No slowdown, no crash, no dark edges | |
| 7 | Anything flicker for a single frame? | Tell me roughly when | |

Then tell me "done" and anything that looked off.

## Result (2026-12-13)
User: "done, no crash, stick feels right now". BUG-012 and BUG-014 closed; BUG-013 guard never fired. New requests: flat portraits (BUG-015), fade to black outside the game camera's view (D-023).
