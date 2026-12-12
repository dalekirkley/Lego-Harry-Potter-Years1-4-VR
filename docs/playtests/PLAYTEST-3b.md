# PLAYTEST-3b — Controllers again, with fixes

**Time:** about 20 minutes. **Headset:** yes, seated.
**What's being tested:**
- Depth of field is off, so the whole table should look sharp.
- In menus and cutscenes, the lower button on **either** controller confirms.
- The game's own vibration is now on, so the controllers can rumble.
- The parts of PLAYTEST-3 that ended up played on the gamepad.

**Already checked by Claude without you:**
- Depth of field off: at the same spot, the picture is about twice as sharp; chairs and the cat are crisp instead of soft.
- 86 unit checks pass, including the new menu layout.
- The 7 Stage 0 safety scenarios pass.

**What happened last time:** your controllers kept working. In the left-handed layout, the **right** controller's buttons are X and Y, and the menus ignore those. Menus now accept either hand.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

**Your buttons**
| Where | Button | Does |
|---|---|---|
| Menus and cutscenes | **lower** button on **either** controller | confirm (A); **hold** in a cutscene to fast-forward |
| Menus and cutscenes | upper button on either controller | back (B) |
| Menus | either stick | move through menus |
| Playing | right stick | walk |
| Playing | **left** lower / upper button | jump (A) / B |
| Playing | **right** lower / upper button | X (use/build) / Y (switch character) |
| Anywhere | menu button | pause |
| Anywhere | both sticks clicked in, held ½ s | re-place the table in front of you |

**Before you start:** put the Xbox gamepad away. Have SteamVR running and both controllers on.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Headset on, seated. Launch **LEGO Harry Potter: Years 1-4**. | Flat screen with the title. | |
| 2 | Get into **Slot 1** using the **right** controller's lower button and a stick. | Menus respond. | |
| 3 | In the opening cutscene, **hold** a lower button for a while, then let go. | About 4× faster while held. How did the **voices** sound? | |
| 4 | In the Leaky Cauldron, look around the whole table: near, far, edges. | Everything sharp, no blurry patches. | |
| 5 | Walk with the **right stick** in each direction. | Harry walks away from you, then in the matching directions. | |
| 6 | Press the **left** lower button to jump, the **right** upper button to switch character and back. | Harry jumps; the character switches. | |
| 7 | Try the right lower button (X), both triggers and both grips once each near furniture. | Tell me what each one did, if anything. | |
| 8 | Smash some furniture for studs. | Do you feel **rumble**? On which hand? | |
| 9 | Pause with the menu button. In the pause menu, use the **right** lower button to resume. | Pause shows; resume works. | |
| 10 | Click both sticks in and hold ½ s. | The table moves to sit in front of you. | |
| 11 | **Swap hands:** hold both grips and both triggers for 2 s. Play a minute, then swap back the same way. | Both controllers buzz each time; the walking stick changes sides. Which side feels better? | |
| 12 | Comfort check after about 10 minutes of play. | Fine / slightly off / uncomfortable. | |
| 13 | Quit through the game's menu, headset off. | The game closes cleanly. | |

When you're done, tell me "**PLAYTEST-3b done**" plus anything odd. If you lose the controllers again, note roughly when; the log now records why.

**Coming next (Stage 4), from your requests:** eye height, a small, limited table turn, and game scale, all adjustable in VR.

## Result — 2026-12-12: not passed (re-test in PLAYTEST-3c)
User report: a smear beside the player right after landing a jump, "as if the motion blur is briefly coming on"; Start/Select on the controllers do nothing. Nothing else reported (depth of field and menus OK).
Findings from the logs:
- SteamVR was treating the Steam Frame controllers as a *generic controller*: two buttons per hand, no Menu/View, no stick clicks seen. The host now asks for the Frame controllers' own profile (`valve/frame_controller`); SteamVR picks it, all 26 bindings accepted (BUG-006).
- Landing smear: the smear fix only replaced an exact match of last frame's camera; landing camera moves slip past it. The game's own `MotionBlurEnabled` switch is now turned off: the game then sends the previous-camera value 0 times per frame instead of ~15 (BUG-007).
- Rumble: still none — the game never asked for rumble in this session or in no-headset runs with spells and actions (BUG-005 stays open).
