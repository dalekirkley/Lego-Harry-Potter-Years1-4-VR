# PLAYTEST-8a — Stutter measurement walk (BUG-008)

**Time:** about 5 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:** nothing new to look at. The mod now writes down, for every headset frame it misses, how long each eye took in the game and how long it waited for the headset. One short walk where you feel the stutter tells me which part is late.

**Already checked by Claude without you:** in the test game (portrait room, supersampling 1.5, a minute of walking) no shaders compiled, there were no slow frames and no missed headset frames, so the stutter only appears with the real headset. 118 unit checks pass; your settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game as usual, load **Slot 1** | — | |
| 2 | Walk around the room where you usually notice the stutter, for about 2 minutes (go in and out of a door or two) | — | |
| 3 | Say roughly when it was worst (e.g. "near the bar", "going through the door") | — | |
| 4 | Quit the game | — | |

Then tell me "done" and where the stutter was worst. I'll read the log myself.

## Results (2026-12-13)
User: "At the start of the actual gameplay there is a drop, in fact after any cutscene or loading screen there is a drop, but I spent 30 seconds before quitting walking back and forth in an area that was constantly doing it."
Log: eye pictures 11-19 ms in the game, 0 ms waiting for the headset. Causes found and fixed: BUGS BUG-008, D-036.
