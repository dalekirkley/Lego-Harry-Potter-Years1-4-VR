# PLAYTEST-4e — Crash test: headset lens off; smoother cutscenes

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Crash (BUG-010):** it only happens in the headset. The headset-only part that changes the game's own memory is the **lens**: the mod writes the headset's field of view into the game's camera. For this one test it's switched off (`vr.headset_lens = false`, already set in your `lhpvr.ini`). **The picture will look zoomed in and too large.** That's expected and only for this test. If it bothers you, look at the monitor mirror instead, or stop.
- **Choppy cutscenes (your report):** on the flat screen the game ran unlimited (200–700 frames a second) and the headset grabbed uneven frames. It now runs one game frame per headset frame at 72 Hz (`vr.flat_pace`). 72 rather than 60: 60 frames on a 72 Hz headset would repeat every fifth frame and still stutter.

**Already checked by Claude without you:** 112 unit checks and the 7 safety scenarios pass; with the mod switched off the save is fine (your report); your table settings are back (height 0.197, turn −19.6, scale 0.354) and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. The zoomed picture in this test can feel odd: stop if it does. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, load **Slot 1** | Menus and loading at 16:9 | |
| 2 | Watch the first cutscene on the flat screen | Smooth, not choppy | |
| 3 | Play to the spot that crashed (second scene after the chest blocks the door) | Picture zoomed in (expected) | |
| 4 | Keep playing for **3 minutes past that spot** (it has crashed up to ~70 s after) | Crash or no crash | |
| 5 | Comfort | Fine / odd but OK / had to stop | |

Just tell me "crashed" or "no crash" (and whether cutscenes were smooth). I'll switch the lens back on afterwards.
