# PLAYTEST-4f — Crash guard; cutscenes with fast-forward

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Crash (BUG-010):** the game crashes in its own collision code: it updates an object whose shape was already deleted. The mod now checks the shape is still alive first and skips that one update if not (`game.collision_guard`). Your headset lens is back on (normal picture).
- **Choppy level cutscenes (your report):** the game did deliver 72 frames a second, but you were holding A, which fast-forwards at 4× speed, so each frame jumped four frames of animation. While fast-forwarding, the game now runs unlimited again (smooth). At normal speed it stays locked to the headset (smooth menus, as you saw).

**Already checked by Claude without you:** in your Slot 1 level the guard is on and never fires during normal play; 112 unit checks and the 7 safety scenarios pass; your table settings (height 0.197, turn −19.6, scale 0.354) and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, load **Slot 1** | Normal picture again (not distorted) | |
| 2 | Watch a level cutscene without pressing anything | Smooth | |
| 3 | Watch one holding A (fast-forward) | Plays fast, but smooth | |
| 4 | Play to the spot that crashed, then **3 minutes past it** | No crash | |
| 5 | Anything odd in that room after the spot (an object you can walk through, something missing or frozen) | Describe it, or "nothing" | |
| 6 | Comfort | Fine / slightly off / uncomfortable | |

Tell me "crashed" or "no crash", plus anything odd at step 5.
