# PLAYTEST-4j — See from the game camera, events and pause on the screen, left stick walks

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested (your four requests, D-022):**
- **Game camera view.** While you play, you now see from where the game's own camera is, in 3D, with head tracking. The world is roughly LEGO-life-size (the camera sits about 2 m behind Harry). The horizon stays level, so look down a little to see Harry. The table view is still there as a setting if you want it back.
- **Cinema screen** for in-level events where the game takes control, and for the pause menu (as well as cutscenes).
- **Left stick walks**, whatever the dominant hand is set to. Buttons stay as they were.

**Already checked by Claude without you:** your Slot 1 save loads into the game-camera view; Start opens the pause menu on the flat screen at once and Resume brings play back; walking with the left stick works; 114 unit checks and the 7 safety scenarios pass; your table settings and both saves are untouched.

> **Comfort — read this first.** This view is new: the game now moves your viewpoint when its camera follows Harry. Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, watch the intro | Smooth, no ghosting | |
| 2 | Load **Slot 1**, watch any cutscene | On the flat screen, smooth, no ghosting | |
| 3 | Walk with the **left** stick | Harry walks | |
| 4 | Look around while playing | You see from behind Harry like the flat game, in 3D, the horizon level | |
| 5 | Walk around for a few minutes, through a door or two | Comfortable; world size feels right (too big / too small?) | |
| 6 | Press the Menu button (pause) | Pause menu on the flat screen straight away | |
| 7 | Resume | Back to the game camera view | |
| 8 | Trigger an in-level event (e.g. a door opening, an object moving on its own) | Switches to the flat screen while you can't move, back afterwards | |

Then tell me "done" and anything that looked off (including how comfortable the moving view felt).

## Result (2026-12-13)
User: "Camera position is correct, though there seems to be some disconnect/drift with the joystick control. It also started to slow down, the FPS for lower and lower, and eventually crashed. Also, lose the vignette." Item 4 passes (view). Stick drift -> BUG-014; slowdown -> BUG-012; crash -> BUG-013; vignette now off by default (`comfort.vignette`).
