# PLAYTEST-4c — The crash, and cutscenes starting from the default view

**Time:** about 20 minutes. **Headset:** yes, seated.
**What's being tested:**
- **Crash after the chest blocks the door (your report, BUG-010):** I could not find the cause from the logs or reach that scene myself. The mod now has a **crash recorder**: if the game crashes again, it writes down exactly where, so I can fix it from that. You only need to play to the same spot.
- **Cutscenes start from the default view (your request):** at every story cutscene the table goes to the default height, turn and size, facing the cutscene camera. Your own height, turn and size are kept separately and come back the moment the cutscene ends. Changing the view during a cutscene only affects that cutscene and is not saved.

**Already checked by Claude without you:**
- In game: the intro cutscenes switched to the default view and back to yours; the pause menu did **not** count as a cutscene.
- 112 unit checks pass; the 7 Stage 0 safety scenarios pass. Your saved table settings are kept (size 0.354, height 0.156, turn −23.8).

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game as usual, put the headset on | The table appears at **your** size, height and turn | |
| 2 | Watch a story cutscene | It switches in one step to the default size/height/turn, facing the cutscene camera | |
| 3 | Let the cutscene end | Your own size, height and turn come back | |
| 4 | During a cutscene, change the height or size (hold left grip + right stick) | It changes for this cutscene only | |
| 5 | After that cutscene, and at the next one | Back to your own view after; the next cutscene starts at the default again | |
| 6 | Open and close the pause menu | The view does **not** jump to the default | |
| 7 | Change your own view during play, then quit and restart the game | Your view is remembered | |
| 8 | Play to the spot that crashed: the second scene after the chest blocks the door | Either no crash, or a crash. If it crashes, just tell me "crashed", nothing else needed | |
| 9 | If it did not crash: play 5 more minutes past it | No crash | |
| 10 | Overall: judder during play | Smooth / some judder / bad | |
| 11 | Overall comfort | Fine / slightly off / uncomfortable | |

If the cutscene view switching feels wrong, set `table.cutscene_default_view = false` in `lhpvr.ini` and tell me.
