# PLAYTEST-4d — Crash fix attempt, 16:9 cutscenes and menus

**Time:** about 15 minutes. **Headset:** yes, seated. **Save:** Slot 1.
**What's being tested:**
- **Crash (BUG-010):** the crash only happens with the smooth picture path. On that path Windows tells the game "your window is covered" (for example when the SteamVR dashboard or a notification appears), which the old path never did, and a 2010 game can mistake that for a broken graphics device. The game is now always told "all fine". This is a likely fix, not a certain one: the crash recorder is still on.
- **16:9 (your request):** menus and loading screens are no longer squashed, and story cutscenes play on a flat 16:9 movie screen using the game's own camera. Your table comes back after.

**Already checked by Claude without you:** minimizing the game window produced the "window covered" message and the game carried on normally; cutscenes switched to the screen and back to the table in your Slot 1 save; 112 unit checks and the 7 safety scenarios pass; your table settings and both saves are untouched.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Start the game, put the headset on | Title and menus on a flat screen, normal shape (not squashed) | |
| 2 | Load **Slot 1** | Loading screen also normal shape | |
| 3 | Watch the first cutscene | It plays on the flat 16:9 screen, framed like the normal game | |
| 4 | Let it end | The table comes back at your own size, height and turn | |
| 5 | Play to the spot that crashed (second scene after the chest blocks the door) | No crash. If it crashes, just tell me "crashed" | |
| 6 | Play 5 more minutes past it | No crash | |
| 7 | Open the SteamVR dashboard for a few seconds, then close it | Game carries on, no crash | |
| 8 | Smoothness during play | Smooth / some judder / bad | |
| 9 | Overall comfort, including the switch between screen and table | Fine / slightly off / uncomfortable | |

If the cutscene screen feels wrong, set `table.cutscene_screen = false` in `lhpvr.ini` to keep cutscenes on the table.
