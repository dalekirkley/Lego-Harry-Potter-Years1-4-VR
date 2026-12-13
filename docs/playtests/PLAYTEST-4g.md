# PLAYTEST-4g — Crash test: both eyes from one spot

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Crash (BUG-010):** the guard caught the deleted object, but the game crashed again a moment later somewhere else. The object is still in use in several places, so the cure must stop it being deleted early. The headset draws left and right eye on alternate game frames, so the game's camera jumps between two spots 144 times a second, and objects at the edge of view flicker between "seen" and "unseen". LEGO games remove some objects when unseen. For this one test both eyes are drawn from the same spot (`vr.debug_same_eyes = true`, already set). **The picture will look flat (no 3D depth).** That's expected and only for this test.
- **Intro choppy again (your report):** my last change switched pacing off whenever fast-forward was on, and pressing A through the menus flicks fast-forward on and off. That's undone; the intro should be smooth like before.

**One question for you:** in the level cutscene, fast-forward was on for the whole 33 seconds. That happens while "A" is held: the A button, or the **left d-pad down**, because you're set to left-handed. Were you holding one of them on purpose to speed it up?

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, load **Slot 1** | Intro and menus smooth again | |
| 2 | Watch a level cutscene **without touching A or the d-pad** | Smooth? | |
| 3 | Play to the spot that crashed, then **3 minutes past it** | Picture flat (expected). Crash or no crash? | |
| 4 | Comfort | Fine / slightly off / uncomfortable | |

Tell me "crashed" or "no crash", whether step 2 was smooth, and the answer to the question above.
