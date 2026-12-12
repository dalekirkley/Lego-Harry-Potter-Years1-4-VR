# PLAYTEST-4b — Judder fix and the view following the game camera

**Time:** about 20 minutes. **Headset:** yes, seated.
**What's being tested:**
- **Judder (your report):** the game itself was running smoothly. The judder came from the mod handing pictures to the headset: each eye was copied through main memory, about 4 ms per eye, so busy scenes missed up to a third of headset frames. The pictures now go to the headset directly on the graphics card, about 0.35 ms per eye.
- **View follows the game camera (your request):** when you enter a new area, when a cutscene or other non-playable moment starts or ends, and at each camera cut in a cutscene, the table turns to look from the game's own camera direction. It turns in **one step** once the game camera stops moving, never as a slow spin, because a spinning world causes nausea.

**Already checked by Claude without you:**
- Direct graphics-card hand-off: game starts windowed and fullscreen, about 4,300 textures/buffers converted with no failures, picture identical, 0.34–0.37 ms per eye (was ~4 ms).
- View turning: 11 logic checks pass; in game, pausing turned the view once to the game camera, walking turned it never.
- 109 unit checks pass; the 7 Stage 0 safety scenarios pass. Your table settings (scale, height, turn) are kept.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game as usual, put the headset on | The table appears as before, nothing looks broken (textures, colours, characters) | |
| 2 | Play normally for 5 minutes, including somewhere busy (Diagon Alley, a level with lots of effects) | Smooth: no regular judder or double images when you or Harry move | |
| 3 | Walk through a door into a new area | Once the new area settles, the view is turned to look the way the game camera looks (one step, no spin) | |
| 4 | Walk around inside one area, turning Harry in circles | The view does **not** turn by itself while you play | |
| 5 | Watch a cutscene (story scene or a short scripted moment) | At its start and at each camera cut, the view turns in one step to the cutscene's camera direction | |
| 6 | Let the cutscene end | You're facing the game camera's direction for play again | |
| 7 | Open and close the pause menu | At most one small turn; the table still behaves normally afterwards | |
| 8 | Hold A during a cutscene | Fast-forward still works | |
| 9 | In the dormitory or a hub, hold A (jump) | Normal jumping, the game does **not** speed up | |
| 10 | Adjust the table (hold left grip, right stick left/right) | Your turn adjustment still works on top of the automatic turning | |
| 11 | Overall comfort during turns and play | Fine / slightly off / uncomfortable | |
| 12 | Quit the game normally | It closes without hanging | |

If anything looks wrong (missing textures, black screen, crash), set `vr.d3d9ex = false` in `lhpvr.ini` to go back to the old picture path, or `table.align_to_game_camera = false` to stop the view turning, and tell me.

Then tell me "PLAYTEST-4b done" with anything that differed. If everything passes, Stage 4 is complete.
