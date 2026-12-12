# PLAYTEST-3 — Playing with the Steam Frame controllers

**Time:** about 25 minutes. **Headset:** yes, seated.
**What's being tested:**
- The Steam Frame controllers now work as the game's gamepad.
- Holding a button fast-forwards cutscenes.
- The sideways smear beside characters should be gone.

**Already checked by Claude without you:**
- The controller-to-gamepad layout and the left/right swap (77 unit checks pass).
- Test button presses still reach the game.
- Fast-forward: the opening cutscene took 156 s normally and 41 s with the button held. It does nothing during play.
- Eye pictures with the smear fix are sharp.
- The 7 Stage 0 safety scenarios pass.

**Can't be checked without you:** the controllers themselves (SteamVR only sends them while the headset is worn), rumble, and the cutscene sound while fast-forwarding.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

**Your button layout (left-handed, the default)**
| Controller | Button | Acts as gamepad | In the game |
|---|---|---|---|
| Left | lower face button | **A** | jump, confirm in menus, **hold in cutscenes to fast-forward** |
| Left | upper face button | B | (game's B action) |
| Right | lower face button | X | (game's X action, e.g. use/build) |
| Right | upper face button | Y | switch character |
| Right | stick | left stick | **walk** |
| Left | stick | right stick | — |
| Either | menu button | Start | pause |
| Both sticks clicked in, held ½ s | L3 + R3 | — | re-place the table in front of you |

**Before you start:** put the Xbox gamepad away so only the VR controllers are used. Have SteamVR running and the controllers on. Saves are backed up.

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Headset on, seated. Launch **LEGO Harry Potter: Years 1-4**. If the game ignores your buttons, click the game window on the PC once. | Flat screen with the title/menu. | |
| 2 | Use the controllers to get into your save (**Slot 1**): the walking stick moves through menus, the left lower button (A) confirms. | Menus respond to the controllers. | |
| 3 | When the opening cutscene starts, **hold** the left lower button (A) for a while, then let go. | Plays about 4× faster while held, normal speed after. Tell me how the **voices** sounded while fast. | |
| 4 | In the Leaky Cauldron, push the **right stick** forward, then the other directions. | Harry walks away from you, then in the matching directions. | |
| 5 | Press A (left lower) to jump, Y (right upper) to switch character and back. | Harry jumps; the character switches. | |
| 6 | Try B, X, both triggers and both grips once each near objects or furniture. | Tell me what (if anything) each one did. | |
| 7 | Walk Harry around and watch him and the other characters closely. | **Sharp outlines**, no smear or row of ghost copies beside them. | |
| 8 | Smash some furniture or objects for studs. Note any **rumble** in the controllers. | Rumble when the game would shake a gamepad (maybe only on some events). | |
| 9 | Press the menu button to pause, then resume. | Pause menu shows; resuming works. | |
| 10 | Click both sticks in and hold ½ s. | The table moves to sit in front of you. | |
| 11 | **Swap hands:** hold **both grips and both triggers** for 2 s. | Both controllers buzz. Now the **left** stick walks and the **right** controller's lower button jumps. | |
| 12 | Play a minute that way, then swap back the same way. Which side feels better? | Your preference decides the default. | |
| 13 | Comfort check after ~10 minutes of play. | Fine / slightly off / uncomfortable. | |
| 14 | Quit through the game's menu, headset off. | The game closes cleanly. | |

When you're done, tell me "**PLAYTEST-3 done**" plus anything odd. I'll read the logs and back up your save.

**If something goes wrong:** take the headset off and tell me. Any of these features can be switched off on its own in seconds.

## Result — 2026-12-12: not passed (re-test in PLAYTEST-3b)
User report: smear gone; depth of field blurs the picture; VR controllers "lost after the intro", switched to the gamepad; requests: eye height control, a small amount of play-area rotation (within the boundary), adjustable game scale.
Findings from the logs:
- Smear (BUG-002): gone, **verified**.
- Controllers: SteamVR delivered every button press and the game had input focus the whole session. During the intro the right controller's lower/upper buttons were pressed repeatedly; in the left-handed layout those are X/Y, which menus and cutscenes ignore. The one left-button press did fast-forward. → BUG-004, fixed with menu mode.
- Rumble: could not happen — the game's own Vibration option was off (`Vibration 0` in pcconfig.txt). → BUG-005, fixed.
- Depth of field → BUG-003, fixed (`DoFEnabled 0`, frame grabs ~2× sharper).
- Steps 4–13 were played on the gamepad, so the controller layout, swap, rumble and fast-forward voices still need the headset.
- Requests filed into Stage 4 (eye height, limited table turn, game scale).
