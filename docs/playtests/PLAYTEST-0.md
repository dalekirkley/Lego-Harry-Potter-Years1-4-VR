# PLAYTEST-0 — Is the mod inside the game? (flat screen, no headset)

**Time:** about 10 minutes. **Headset:** not needed — take it off for this one.
**What's being tested:** the mod loads inside LEGO Harry Potter, shows a small marker, and changes nothing else about the game.
**Already checked by Claude without you:** mod loads in the real game (log), safe mode works in the real game, uninstall restores the game to stock, 7 automated scenarios + 22 unit checks green.
**Bug-report button:** not built yet (Stage 3). For now, just tell me in chat what you saw and roughly when.

The mod is already installed. Write what happened in the "Result" column (a word or two is fine), or just tell me in chat.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Open Steam and launch **LEGO Harry Potter: Years 1-4** as normal. | The game starts like a normal game (logos, then menu). No error boxes. | |
| 2 | Look at the **top-left corner** of the screen once the game is showing. | A small **green square blinking** twice a second. That square is the mod saying "I'm in." | |
| 3 | Watch the intro and menu screens for 30 seconds. | Everything else looks normal: no flicker, no black screen, no odd colours. | |
| 4 | Start a **New Game** (any save slot) and play the first few minutes of Year 1. | Game plays normally; the green square stays in the corner. | |
| 5 | Pause the game (Esc) and look at the pause menu. | Menu looks normal; square still there. | |
| 6 | Quit the game through its own menu (Quit / Exit to Windows). | The game closes cleanly — no "stopped working" box. | |
| 7 | Anything else odd? Stutter, sound problems, controls? | Nothing unusual. | |

When you're done, tell me "**PLAYTEST-0 done**" plus anything that looked wrong. I'll read the mod's log and back up your new save file.

**If the game won't start or crashes:** tell me. You can always play without the mod — I'll remove it in seconds and the game is checked back to stock automatically.

## Results — 2026-12-08 (user, flat screen)
User report: "green square showed and everything worked" — items 1–7 pass, nothing odd reported.
Log (21:27): known build, ACTIVE, device hooked, marker drawn every frame (11,260 frames in first 10 s), 0 warnings/errors. No Windows crash events for the game. Clean quit.
First save created: `%APPDATA%\WB Games\LEGO® Harry Potter™\SavedGames\Slot1\` — backed up to `backups\saves\2026-12-08_213220_after-playtest-0\`.
Verdict: **Stage 0 passed.** No bugs logged.
