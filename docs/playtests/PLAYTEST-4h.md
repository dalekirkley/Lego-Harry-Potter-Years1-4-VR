# PLAYTEST-4h — Ghosting fix; record the crash run

**Time:** about 5 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Ghosting in the cutscene after loading (your report):** the mod only removed the game's motion blur while the table was showing; on the cutscene screen the blur came back and showed as ghosting. It's now removed whenever the headset is in use (`render.no_motion_blur`).
- **Crash (BUG-010): recording, not fixing.** Drawing both eyes from one spot didn't help either, so I've ruled out every part I can switch off. What I'm missing is a way to make it crash here myself. The mod now logs your button presses and stick directions (`diagnostics.input_log`), so I can replay your exact route to the crash on my side and test fixes without your headset time. 3D is back on.

**Already checked by Claude without you:** the input log records presses; 112 unit checks and the 7 safety scenarios pass; your table settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, load **Slot 1** | Smooth intro as before | |
| 2 | Watch the cutscene after loading | No ghosting / double images | |
| 3 | Play to the crash **the way you always do** | It will probably crash. That's fine: this run is the recording | |

Then tell me "done", and whether step 2 still had ghosting.
