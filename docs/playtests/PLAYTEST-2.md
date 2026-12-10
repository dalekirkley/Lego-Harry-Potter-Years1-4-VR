# PLAYTEST-2 — First look in the headset (stereo 3D)

**Time:** about 20 minutes. **Headset:** yes, Steam Frame, seated.
**What's being tested:** the game is now sent to the headset in 3D. In menus you see a flat screen floating in front of you. Once you control Harry, the world becomes a LEGO model on a table in front of you that you can look around with your head. Your controllers aren't used for VR yet (that's Stage 3), so play with a gamepad, or with the Steam Frame controllers acting as one.

**Already checked by Claude without you:**
- The headset program starts by itself and connects to SteamVR.
- It sends 72 frames a second. In menus you get a flat screen; in play you get two eye pictures.
- The table is placed in front of you when play starts.
- Recentering works.
- The game picture looks normal in both eye pictures.
- 67 unit checks and the 7 Stage 0 scenarios all pass.

**Known limits, not bugs:**
- The picture is a bit softer than your headset can show.
- About 1 frame in 9 repeats the previous picture. SteamVR smooths head turns over it, but fast head turns might look slightly jittery.
- The HUD (hearts, studs) is stuck to your view and shows in both eyes. It moves onto the table in a later stage.
- The opening scene uses the game's own camera on the flat screen.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through it. Take the headset off and wait an hour before trying again. Any nausea is a top-priority bug, so please tell me.

**Before you start:** SteamVR running, headset on and tracking, gamepad or controllers on. Saves are backed up (`backups\saves\2026-12-09_194547`).

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Sit down. Put the headset on, then launch **LEGO Harry Potter: Years 1-4** from Steam (from the headset's desktop/library, or ask someone to click it). | After a few seconds a **flat screen** floats in front of you with the game's title/menu on it. | |
| 2 | If the game seems frozen or ignores your gamepad, the game window on the PC has lost focus. Click the game window once (the game pauses when it isn't the active window). | The game responds. Tell me if this was needed. | |
| 3 | Load your save (**Slot 1**). The opening scene plays. | Opening scene on the flat screen. | |
| 4 | Once you control Harry, look straight ahead. | The Leaky Cauldron as a **3D model on a table** in front of and a bit below you, Harry near the middle. Both eyes agree (no double image). | |
| 5 | Lean your head slowly left, right, forward and back. | The model **stays put in the room** while you move around it, like a real object. | |
| 6 | Hold both sticks pressed in (L3 + R3) for half a second. | The table jumps to sit in front of wherever you're facing. | |
| 7 | Walk Harry around the room for a minute. | The table glides to keep Harry centred, and stick forward still moves him away from you. | |
| 8 | How big does Harry look? | Tell me: tiny toy / about right / too big. A minifig should feel about toy-sized (~4 cm). | |
| 9 | Does the depth look right, or does the world feel flat, cross-eyed or stretched? | Your gut feeling is enough. | |
| 10 | Look at the shadows, the lights/glows, and the windows or shiny floors. | Each looks the **same in both eyes**: nothing that only one eye sees, nothing smeared or doubled. Close one eye then the other if unsure. | |
| 11 | Turn your head quickly left and right a few times. | Note any judder or black edges. A little jitter is expected (see known limits). | |
| 12 | Pause (Start), look at the menu, resume. | Pause shows on the flat screen or on the table; resuming brings the 3D table back. | |
| 13 | Comfort check after ~10 minutes of play. | Tell me: fine / slightly off / uncomfortable. | |
| 14 | Quit through the game's menu, then take the headset off. | The game closes; the headset returns to SteamVR home. | |

When you're done, tell me "**PLAYTEST-2 done**" plus anything odd. I'll read the logs and back up your save.

**If something goes wrong:** take the headset off and tell me. VR can be switched off in seconds (the game then plays flat on the monitor as before).

## Result — 2026-12-09
PASS: all items worked (user). Host log: 72 fps to the headset, game 66–70 pairs/s; no warnings/errors. Save backed up to backups\saves\2026-12-09_200144.
User notes:
- Still needs a way past the opening cutscene → Stage 3, first item (`cutscene.fast_forward_hold`, D-008; the game has no skip control, D-006).
- Graphical smearing beside each moving character → BUG-002, fixed the same day (`render.no_motion_blur`); recheck in PLAYTEST-3.
