# PLAYTEST-4l — Fade outside the game's view, flat portraits

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Fade to black outside the game camera's view** (D-023). The game camera sees much less than the headset does (about 38° tall and 62° wide, against about 100° for each eye). Everything outside that window now fades to black with a soft edge, so the gaps and cut-away walls the game never built for its camera are hidden. If the window feels too small, I can widen it (`play.outside_view_window`) or soften the edge. **Known cost:** the hearts and stud counter sit at the edge of the picture, so they fade too. Placing them properly is planned for the HUD stage.
- **Flat portraits** (BUG-015). Cameras that paint pictures for the game (my best guess for the Hogwarts moving portraits) are no longer moved with each eye, so the picture should be flat inside the frame. I couldn't check this on my PC because your save is in the Leaky Cauldron.

**Already checked by Claude without you:** the fade shader compiles and the host starts with it; the fade applied to a captured game frame gives the expected window; Slot 1 loads and plays normally; 118 unit checks and the 7 safety scenarios pass; your settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Load **Slot 1** and play | A clear window where the game camera looks, black around it with a soft edge | |
| 2 | Turn your head left/right/up/down | The black stays fixed to the game's view; no flicker at the edge | |
| 3 | Walk around for a few minutes | The window moves smoothly with the game camera; comfortable | |
| 4 | Is the window too small / the edge too hard? | Tell me ("wider", "softer", or "fine") | |
| 5 | Go somewhere in Hogwarts with moving portraits | The picture inside each frame is flat | |
| 6 | Pause, cutscenes | Still on the flat screen, no black fade there | |

Then tell me "done" and anything that looked off.

## Result (2026-12-13)
User: "the view window is too restrictive for a VR game, and needs to be open up. Make it adjustable, and show the values on screen as I adjust, and I will tell you the right value." "The portraits should be completely independent of the rest of the game cameras, and never move beyond the initial game set value." The crash in the log was the user closing the game from SteamVR (BUG-016, not a bug).

