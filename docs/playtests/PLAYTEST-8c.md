# PLAYTEST-8c — HUD on a panel that follows your gaze (Stage 8)

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1 (play normally, progress is fine).
**What's being tested:** `hud.panel` (on by default). The on-screen info (studs counter, progress numbers, "Press F2 / any button to start" for player 2, text messages) used to be painted on each eye at the same spot, so it looked infinitely far away, stuck to your face and cut off at the lens edges. Now it is on a see-through panel about 1.4 m in front of you. Small head turns leave it still; look further away and it glides after you.

**Already checked by Claude without you:** in the test game (fake headset, Slot 1, Leaky Cauldron) the HUD is gone from the eye pictures, the HUD picture is captured with its see-through background intact (studs 73,220, 2.8 %, 1/167, the five counters, the F2 prompt), switching `hud.panel` off brings the old HUD back at once, menus/title/load screen are unchanged, 118 unit checks pass. **Not checked:** the panel itself - only the real headset can show it.

**Known, not done yet:** the hearts and character faces are tiny 3D models with their own cameras, not flat pictures, so they will probably still be stuck to your eyes (item 7 checks). The spell-target ring (BUG-018) is part of the 3D scene, not the HUD.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, load **Slot 1** | Menus and loading on the flat screen as before | |
| 2 | When you get control in the Leaky Cauldron | Studs counter, progress numbers and the "Press F2" text on a panel in front of you, at a real distance (both eyes agree) | |
| 3 | Turn your head a little left and right (less than about 20°) | The panel stays put | |
| 4 | Look well to one side, then back | The panel glides after you smoothly, no jumps | |
| 5 | Look down at the table, then up | The panel follows you down and up, without hiding the table | |
| 6 | Read everything on it | Readable, not too big, not too small, not too close | |
| 7 | Go into a level (Continue Story) and play a minute | Hearts and character faces: on the panel, or still stuck to your eyes? | |
| 8 | Collect some studs | The counter changes on the panel | |
| 9 | Watch one cutscene | Cutscene on the flat screen as before; the panel is gone during it | |
| 10 | Pause the game (Menu button) | Pause menu on the flat screen as before | |
| 11 | Hold X near something you can use magic on, press the snapshot button | (for BUG-018) a snapshot of the target ring | |
| 12 | Any other moment where text or pictures look stuck to your face? | Tell me where | |
| 13 | Quit the game | Quits normally | |

Then tell me "done", with the answers to items 6, 7 and 12. I'll read the logs myself.

## Results (2026-12-14, partial)
User: "seems good". Log (07:33–07:43): headset session, the headset program found the HUD picture and showed the panel (1.3 m wide, 1.4 m away), no errors, 0 missed headset frames. No snapshot taken (item 11). Still open: item 6 (size/distance), item 7 (hearts and faces), item 12.
Follow-up (user): item 7 - hearts and faces "follow correctly" (on the panel). New: "a slight camera shake in the right eye view" -> BUG-019.
Follow-up (user, 2026-12-14): item 12 - nothing else stuck to the face ("didn't see anything"). Still open: item 6 (size/distance), item 11 (BUG-018 snapshot).
Follow-up (user, 2026-12-14): item 6 - HUD "seems fine" (size/distance OK). Only item 11 (BUG-018 snapshot) still open.
Follow-up (user, 2026-12-14): item 11 - snapshots taken (snap-160217-01, snap-160220-02); the old WINDOW/EDGE/SS readout covered part of the picture (readout removed, D-040). Target-ring analysis for BUG-018 pending.
