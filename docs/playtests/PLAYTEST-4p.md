# PLAYTEST-4p — Headset-fixed "Return To Play Area", SteamVR picture size, and one portrait snapshot

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Return To Play Area** (D-027). It is now drawn by SteamVR itself, fixed to your headset, so both eyes agree and it stays in the middle of your view wherever you look. It triggers sooner: about **20 cm** from where you recentred, sideways, forwards or up/down, and is fully black 5 cm later.
- **Picture size from SteamVR** (D-027). The game now draws at the size SteamVR recommends for your headset × **supersampling** (`SS`, 0.5 to 2.5), no longer tied to your monitor. To make that possible, the game runs in a window on the monitor in VR (ignore the monitor). Hold the **adjust grip** (the one you use to move the table) and push the **left stick** up or down; `SS` shows under WINDOW/EDGE. The headset's part changes **straight away**; the game's own drawing size follows the **next time you start the game**.
  1.0 = the game draws 3936x2216 (a little more than before). 1.5 = 5904x3324, which is heavy: watch for stutter.
- **App name**: SteamVR had been running since yesterday evening and remembered the old name. A restart should fix it (step 1).

**Already checked by Claude without you:** host and mod build; the new message shader compiles; a test build that forced the message on ran 300+ headset frames with both new layers and no SteamVR errors; the game draws at the SteamVR size (checked at SS 1.0 and 1.5, picture whole in both eyes); SS changes live in the headset program and saves; Slot 1 loads; 118 unit checks pass; your settings and both saves are untouched.
**Not yet seen by anyone:** what the message looks like in the headset.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | **Before starting:** fully close SteamVR (its window → Exit, or right-click its tray icon → Exit), then start the game as usual | — | |
| 2 | Open SteamVR's dashboard while the game runs | The app is called "LEGO Harry Potter: Years 1-4" | |
| 3 | Load **Slot 1**; recentre; lean about 25 cm to one side | Fades to black; "Return To Play Area" appears straight ahead, sharp, single (not doubled) | |
| 4 | While it shows, turn your head left and right | The message stays in the middle of your view | |
| 5 | Sit back where you were | The game comes back | |
| 6 | Lean forward, then sit up tall | Each one fades soon enough (not too eager, not too late?) | |
| 7 | In the game view, hold the adjust grip and push the left stick up | `SS` rises (e.g. to 1.50); the picture changes within a second; let go to save | |
| 8 | Quit the game, start it again, load Slot 1 | Smoother edges; no stutter? (if it stutters, lower SS) | |
| 9 | Try a lower SS (e.g. 1.0) the same way and compare | Keep the one you like best | |
| 10 | **Portraits:** stand in front of a moving portrait. Move your head slowly side to side and watch the inside of the picture | — | |
| 11 | While it looks wrong, hold the adjust grip and **click the left stick** (snapshot) | One buzz | |
| 12 | Same snapshot while a magic selection icon is showing | One buzz | |

Then tell me "done", plus for step 10: does the inside of the picture look like **a little 3D room behind the frame** (things inside shift against each other as you move), or does **the whole flat picture slide** inside the frame? Also tell me which SS you liked best.

## Result (2026-12-13, user)
- Supersampling: "works great" (saved 2.00).
- Play area: "Moving outside boundary is good" (trigger at 0.25 m) but the text should follow "logical VR placement" → D-029 tag-along.
- App name: "still wrong in Steam VR menu" (SteamVR was not restarted) → D-029 own identity.
- Portraits: "STILL following VR headset movement"; no snapshot taken.
