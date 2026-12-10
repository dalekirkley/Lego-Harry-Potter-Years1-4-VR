# PLAYTEST-1 — The tabletop view (flat screen, no headset)

**Time:** about 15 minutes. **Headset:** not needed, so leave it off for this one.
**What's being tested:** the game is now shown like a LEGO model on a table that you look down on from your seat. The table follows Harry around. Until the headset is hooked up (Stage 2), your "head" is a fixed spot: a bit back from the table and above it.
**Already checked by Claude without you:**
- The view replaces the game camera, and the whole room is drawn.
- The HUD's little 3D portraits are left alone.
- The table follows Harry and jumps to whichever character you switch to.
- The view stays put when the pause menu opens.
- The game reads the stick relative to its own (now hidden) camera, and the mod corrects for that.
- 57 unit checks and the 7 Stage 0 scenarios all pass.

**Controller:** use an Xbox-style controller if you have one. A keyboard works too, but walking directions may feel turned. That's expected for now (the keyboard can't be corrected; your VR controllers will be in Stage 3), so just tell me how it felt.
**Comfort:** this is a flat screen, but the view does glide after Harry. If you feel even slightly queasy, stop and tell me. That counts as a top-priority bug.

The mod is already installed with normal settings. Write a word or two in "Result", or just tell me in chat.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Launch **LEGO Harry Potter: Years 1-4** from Steam as usual. | Normal start; small green square top-left. | |
| 2 | Load your save (**Slot 1**). The opening scene plays. | The opening scene looks like the normal game for now. Cutscenes get their own treatment in a later stage. | |
| 3 | Once you control Harry in the Leaky Cauldron, look at the screen. | You're looking **down at the room from above**, like a model on a table, with Harry near the middle. The ceiling is mostly see-through (dark beams cross it). | |
| 4 | Push the stick **forward** for a second, then **right**, **back** and **left**. | Harry walks **up the screen** (away from you), then right, down and left, matching your stick. | |
| 5 | Walk across the whole room and back. | The view **glides** after Harry smoothly. It never spins, tilts or shakes. | |
| 6 | Stand still and watch for 10 seconds. | Nothing moves on its own; the "table" stays perfectly still. | |
| 7 | Press **Y** (or the switch-character key) to switch to Ron and back. | The view glides over to the other character, then back. | |
| 8 | Look at the HUD: hearts, studs, character portrait. | They look like normal, in their usual places. | |
| 9 | Pause (Start/Esc), look at the menu, resume. | The view behind the menu stays still; the game resumes normally. | |
| 10 | Walk out of the Leaky Cauldron into Diagon Alley (through the back yard / wall) if you can. | After loading, the view **jumps** (no long glide) to Harry, still looking down from above. | |
| 11 | Wander for a few minutes. Note any spot where walls, roofs or ceilings **hide Harry**. | Tell me roughly where. This decides how we handle ceilings and roofs. | |
| 12 | Is the view **too close / too far / too high / too low**? | Your gut feeling is enough. | |
| 13 | Quit through the game's menu. | The game closes cleanly. | |

When you're done, tell me "**PLAYTEST-1 done**" plus anything odd. I'll read the log and back up your save.

**If something goes wrong:** tell me. The tabletop view can be switched off in seconds and the game goes back to its normal camera.

## Result — 2026-12-09
PASS: all items worked (user). Log clean (no warnings/errors). Save backed up to backups\saves\2026-12-09_190014.
User notes → D-008: hold-to-fast-forward cutscenes (Stage 3); fade walls/roofs that hide Harry (Stage 4).

