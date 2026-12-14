# PLAYTEST-4q — Steady moving portraits, the "Return To Play Area" message in the room, SteamVR name

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Moving portraits** (BUG-015, D-030, setting `render.portraits_steady`). The game picked each portrait's picture size and the part of its little scene to show by measuring the canvas from the camera. In VR that camera is your eye, so the measurement swung with your head and the painting slid and blurred. Now portraits are always drawn whole, at full size. The painting should look like a sharp, flat picture that stays still in its frame.
- **"Return To Play Area"** (D-029, never seen yet): the message now sits in the room about 1.5 m ahead at eye height, and follows your gaze lazily.
- **App name** (D-029, never seen yet): the mod now has its own SteamVR entry.

**Already checked by Claude without you:** in the portrait room (Continue Story door from Slot 1), photos from a test head 15 cm left, 15 cm right and left again show the same sharp painting (a wizard in red robes against a stone wall) in the same place; with the fix off they differ (blurry strips). Both eyes show it. 144 game frames per second, no errors in the log, 118 unit checks pass, your settings and both saves are untouched.
**Not yet seen by anyone:** how the portraits look in the headset, and the room-placed message.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | **Before starting:** fully close SteamVR (its window → Exit), then start the game as usual | — | |
| 2 | Open SteamVR's dashboard while the game runs | The app is called "LEGO Harry Potter: Years 1-4" | |
| 3 | Load **Slot 1**, go through the Continue Story door to the room with the moving portrait | — | |
| 4 | Look at the moving portrait. Move your head slowly side to side and up and down | The painting stays still in its frame, like a flat picture; the figure in it moves on its own (animation) | |
| 5 | Lean in close to it | Sharp, not blurry or streaky | |
| 6 | Compare with the rest of the room | Nothing else changed (walls, characters, other pictures) | |
| 7 | If any portrait still looks wrong: hold the adjust grip and **click the left stick** (snapshot) | One buzz | |
| 8 | Recentre; lean about 25 cm to one side | Fades to black; "Return To Play Area" appears ahead of you in the room, sharp, single (not doubled) | |
| 9 | While it shows, turn your head left and right slowly | The message drifts after your gaze and settles in front of you again | |
| 10 | Sit back where you were | The game comes back | |
| 11 | If you see a magic selection icon at the wrong depth (BUG-018), take a snapshot as in step 7 | One buzz | |

Then tell me "done", plus: do the portraits look right now? Anything odd about the message's placement?

## Result (2026-12-13, user)
- Portraits: "You fixed it!" -> BUG-015 fixed.
- Message placement (steps 8-10) and app name (step 2): "Both other items are clear now too" -> D-029 confirmed.
