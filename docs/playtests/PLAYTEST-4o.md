# PLAYTEST-4o — Play-area fade, new name, and two snapshots for me

**Time:** about 10 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Return To Play Area** (D-025). Move your head more than about 35 cm sideways/forwards (or 30 cm up/down) from where you recentred: the picture fades to black and "Return To Play Area" appears. Move back and it clears. The writing uses the game's own menu font, in its menu blue.
- **App name**: SteamVR should now show "LEGO Harry Potter: Years 1-4" instead of F.E.A.R. VR.
- **Snapshot button (new)**: hold the **adjust grip** and **click the left stick**. The controllers buzz once. That saves what both your eyes see plus every camera the game is using at that moment, so I can see exactly what you see.

**Already checked by Claude without you:** host and mod build; the message picture checked offline; the snapshot saves both eyes and the camera list; Slot 1 loads and plays; 118 unit checks and the 7 safety scenarios pass; your settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Open SteamVR's dashboard while the game runs | The app is called "LEGO Harry Potter: Years 1-4" | |
| 2 | Load **Slot 1**; lean far to one side | Fades to black, "Return To Play Area" appears in the game's lettering | |
| 3 | Sit back where you were | The game comes back | |
| 4 | Lean forward and down the same way | Same fade and message | |
| 5 | Stand in front of a moving portrait, move your head so it "tracks" you, and take a **snapshot** while it looks wrong | A buzz | |
| 6 | Target something with magic so the selection icon shows, and take a **snapshot** | A buzz | |
| 7 | Anything else that looks wrong: take a snapshot | A buzz | |

Then tell me "done", whether the play-area size feels right, and anything that looked off.

## Result (2026-12-13, user)
- Return To Play Area: triggered (log: "head left the play area" at 0.45 m sideways) but "should present correctly in VR, so they align with headset, and the trigger ... needs to be more aggressive" → D-027 (headset-fixed layers, 20 cm).
- App name: "still called F.E.A.R VR in Steam VR" → SteamVR logged the new name since 13:14; its dashboard cached the old one (SteamVR running since 2026-12-12 21:26). Restart SteamVR (PLAYTEST-4p step 1).
- Portraits: "still wrong, no change at all" → BUG-015 new lead. No snapshots were taken (no adjust-mode lines in the log).
- New asks: SteamVR-based resolution + supersampling 0.5–2.5 (D-027); FSR 3 / DLSS look-into (D-028).
