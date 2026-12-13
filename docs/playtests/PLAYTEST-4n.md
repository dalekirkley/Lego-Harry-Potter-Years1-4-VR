# PLAYTEST-4n — Portraits held still

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Portraits** (BUG-015, third try). Each camera that paints a portrait is now held exactly where the game first put it, so moving your head should no longer change what's inside the frame. The game's attempts to move them are recorded in the log, so I can see whether this was the cause even if something still looks off.
- **Your view window values** (2.5 / 1.0) are now the defaults. Also fixed: the WINDOW/EDGE numbers could stay on screen all the time; now they only show while you adjust.

**Already checked by Claude without you:** the numbers only show while adjusting; Slot 1 loads and plays; 118 unit checks and the 7 safety scenarios pass; your settings and both saves are untouched. I couldn't walk to the portraits myself (your save starts in a room without them).

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Load **Slot 1** and play | Your window size (2.5, soft edge); no numbers on screen | |
| 2 | Walk to the moving portraits you saw last time | Portraits visible | |
| 3 | Stand still and move your head left/right, up/down | The picture inside each frame does **not** shift or follow your head | |
| 4 | Walk past the portraits | The picture stays still inside its frame | |
| 5 | Play on for a few minutes | Nothing else in the room looks frozen or wrong | |

Then tell me "done" and how the portraits look.

## Result (2026-12-13)
User: "I forced the game exit, the animated portraits are still reacting to VR headset movement." New: magic selection icon depth (BUG-018); fade to black with "Return To Play Area" when the head leaves the play area (D-025); rename the app from F.E.A.R VR (D-025).

