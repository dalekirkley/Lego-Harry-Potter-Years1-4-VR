# PLAYTEST-3c — Steam Frame controllers, all buttons

**Time:** about 15 minutes. **Headset:** yes, seated.
**What's being tested:**
- SteamVR now recognises your controllers as **Steam Frame controllers**, not "generic", so every button reaches the game.
- The game's motion blur is fully off, so landing a jump shouldn't smear.

**Already checked by Claude without you:**
- SteamVR picks the Steam Frame profile for both hands and accepts all 26 button bindings.
- With the game's motion blur switch off, the blur pass stops running entirely (measured).
- 91 unit checks pass, including the new button layout. The 7 Stage 0 safety scenarios pass.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

**Your buttons (left-handed, the default).** Buttons do what their label says:
| Controller | Button | Does |
|---|---|---|
| Right | **A / B / X / Y** | A = jump/confirm (hold in cutscenes to fast-forward), B = back, X = use/build, Y = switch character |
| Right | **stick** | walk, move through menus |
| Right | **Menu** button | Start (pause) |
| Left | **View** button | Select (Back) |
| Left | **d-pad** | a second A/B/X/Y under your left thumb: **down = A**, right = B, left = X, up = Y |
| Left | stick | camera stick (the game barely uses it) |
| Both | triggers, grips, bumpers | the game's triggers and shoulder buttons (sides swapped for left-handed) |
| Both | both sticks clicked in, held ½ s | re-place the table in front of you |

**Before you start:** put the Xbox gamepad away. Have SteamVR running and both controllers on.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Headset on, seated. Launch the game. At the title, press the right **Menu** button. | The game starts ("Press Start"). | |
| 2 | Get into **Slot 1** with the right stick and **A**. | Menus respond. | |
| 3 | In a cutscene, **hold A** (or left d-pad down) for a while, then let go. | About 4× faster while held. How did the **voices** sound? | |
| 4 | Walk with the right stick. Jump with **A**, then with **left d-pad down**. | Both jump. | |
| 5 | Jump and land 10 times while watching beside Harry. | **No smear** at landing; characters stay sharp. | |
| 6 | Press **Menu** to pause, then resume. Press **View** once in play. | Pause works. Tell me what View did, if anything. | |
| 7 | Try **X**, **Y**, both triggers, both grips and both bumpers once each. | Tell me what each one did, if anything. | |
| 8 | Smash some furniture. | Any **rumble**? (The game may not rumble at all; just tell me.) | |
| 9 | Click both sticks in and hold ½ s. | The table moves to sit in front of you. | |
| 10 | **Swap hands:** hold both grips and both triggers for 2 s, play a minute, then swap back the same way. | Both controllers buzz; the walking stick changes sides. Which side feels better? | |
| 11 | Comfort check. | Fine / slightly off / uncomfortable. | |
| 12 | Quit through the game's menu, headset off. | The game closes cleanly. | |

When you're done, tell me "**PLAYTEST-3c done**" plus anything odd.

**Coming next (Stage 4), from your requests:** eye height, a small, limited table turn, and game scale, all adjustable in VR.

## Result — 2026-12-12: passed
User: "PLAYTEST-3c done", nothing odd reported.
Logs: SteamVR used `/interaction_profiles/valve/frame_controller` for both hands; presses arrived for A, B, X, Y, Menu and d-pad down/up/right; no blur uploads during play. Not seen in the log (session ~3 min): View, bumpers, stick clicks (recenter), hand swap, rumble — carried into the Stage 4 playtest.
