# PLAYTEST-4p — Headset-fixed "Return To Play Area", SteamVR picture size, and one portrait snapshot

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Return To Play Area** (D-027). It is now drawn by SteamVR itself, fixed to your headset, so both eyes agree and it stays in the middle of your view wherever you look. It triggers sooner: about **20 cm** from where you recentred, sideways, forwards or up/down, and is fully black 5 cm later.
- **Picture size from SteamVR** (D-027). The headset picture now follows SteamVR's own recommended size. **Supersampling** (`SS`) raises or lowers it, from 0.5 to 2.5. Hold the **adjust grip** (the one you use to move the table) and push the **left stick** up or down; `SS` shows under WINDOW/EDGE. It saves when you let go and applies the **next time you start the game**.
  Honest limit: your monitor tops out at 4K, and the game will only draw at sizes your monitor lists. Above 1.0, only SteamVR's side gets bigger; the game's own picture stays at 4K. Below 1.0 the game drops to 1440p (about 0.75) or 1080p (about 0.5).
- **App name**: SteamVR had been running since yesterday evening and remembered the old name. A restart should fix it (step 1).

**Already checked by Claude without you:** host and mod build; the new message shader compiles; a test build that forced the message on ran 300+ headset frames with both new layers and no SteamVR errors; the picture size is read from SteamVR (2216 per eye recommended); the SS setting changes and saves; Slot 1 loads; 118 unit checks pass; your settings and both saves are untouched.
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
| 7 | In the game view, hold the adjust grip and push the left stick up | `SS` rises (e.g. to 1.50); let go to save | |
| 8 | Quit the game, start it again, load Slot 1 | Picture looks the same or a little smoother | |
| 9 | Set `SS` to about 0.75, restart, compare | Softer picture (game draws 1440p); put it back to what you like best | |
| 10 | **Portraits:** stand in front of a moving portrait. Move your head slowly side to side and watch the inside of the picture | — | |
| 11 | While it looks wrong, hold the adjust grip and **click the left stick** (snapshot) | One buzz | |
| 12 | Same snapshot while a magic selection icon is showing | One buzz | |

Then tell me "done", plus for step 10: does the inside of the picture look like **a little 3D room behind the frame** (things inside shift against each other as you move), or does **the whole flat picture slide** inside the frame? Also tell me which SS you liked best.
