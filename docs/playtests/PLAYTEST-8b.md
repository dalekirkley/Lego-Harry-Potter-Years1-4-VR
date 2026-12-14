# PLAYTEST-8b — Are the drops gone? (BUG-008)

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:** two fixes, both on by default:
- `perf.no_loading_cap`: the game used to slow itself to 60 pictures a second whenever it was loading (after every loading screen and cutscene, and while walking into areas that load in). The headset needs 144.
- `render.texture_staging`: the game's loading no longer holds up the drawing.

**Already checked by Claude without you:** in the test game (Slot 1, start area and the portrait room, supersampling 1.5) the headset missed 24-60 frames each time control came back. Now it misses none, including while walking. Pictures and textures look normal, 118 unit checks pass, and both saves are untouched.

**Known and left alone:** at the very end of a loading screen there may be one short freeze (about 0.1 s) on the flat loading picture. It was there before.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game as usual, load **Slot 1** | Loads as before | |
| 2 | The moment you get control at the start | No drop (or a much smaller one than before) | |
| 3 | Go through the Continue Story door into the next room | Loads as before | |
| 4 | When you get control there | No drop | |
| 5 | Walk back and forth in the area where it was "constantly doing it" for about a minute | Smooth | |
| 6 | Watch one cutscene to its end | Smooth when control comes back | |
| 7 | Look at a few walls, floors and the moving portraits up close | Textures look normal (no black, missing or scrambled surfaces) | |
| 8 | Quit the game | Quits normally | |

Then tell me "done", with anything that still stutters and roughly where. I'll read the log myself.

## Results (2026-12-13)
User: "All stuttering, including cutscenes, is gone. Great job!" All items passed.
