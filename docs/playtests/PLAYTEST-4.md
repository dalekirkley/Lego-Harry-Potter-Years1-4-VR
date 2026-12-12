# PLAYTEST-4 — Table controls, smoother new areas, comfort

**Time:** about 30 minutes (including 10+ minutes of normal play). **Headset:** yes, seated.
**What's being tested:**
- Your requests: **eye height**, a **small table turn** and **game scale**, all adjustable in VR and remembered.
- **Less stutter in new areas:** the first time the game meets a new shader it freezes briefly while compiling it. The mod now compiles half of that on a spare CPU core, so these freezes are about 40% shorter overall and the worst ones 3–5× shorter. (The see-through roofs are gone, as you asked.)
- **Comfort vignette:** the edges of your view darken only when the table slides faster than Harry runs.
- Leftovers from PLAYTEST-3c: hand swap, recenter, the View button.

**Already checked by Claude without you:**
- Height, turn, scale, the ±45° turn limit, reset, and saving to the settings file all work (test file + pictures).
- Shader stutter: empty-cache test runs, game held up 9.2 s → 5.5 s, worst freeze ~310 ms → 60–106 ms; the shaders built are byte-identical to the game's own.
- Vignette: corners darken while the table slides fast, clear when still.
- 98 unit checks pass; the 7 Stage 0 safety scenarios pass.

> **Comfort — read this first.** Stop at the first sign of feeling **warm, sweaty, or dizzy**. Don't push through. Take the headset off and wait an hour. Any nausea is a top-priority bug; please tell me.

**New: adjusting the table** — hold the **left grip** (middle fingers, left hand), then:
| While holding the left grip | Does |
|---|---|
| Right stick up / down | table higher / lower (your eye height over the table) |
| Right stick left / right | turn the model in place (stops at 45° each way; you feel a tick) |
| Left stick up / down | game bigger / smaller |
| Click the right stick | back to the defaults |
| Let go of the grip | settings are saved |

Your other buttons are as in PLAYTEST-3c (A/B/X/Y as labelled, right stick walks, Menu = pause, View = Select, left d-pad = second A/B/X/Y).

| # | Do this | You should see | Result |
|---|---|---|---|
| 1 | Headset on, seated. Launch the game, load **Slot 1**, get to the Leaky Cauldron. | The room looks normal again (roofs and walls back). Your table height/turn/size from last time are kept. | |
| 2 | Hold the left grip, push the right stick up and down. Find a height you like. | The table moves up/down smoothly. | |
| 3 | Still holding, push the right stick left/right. | The model turns in place, stops at 45° with a tick. Walking "forward" still goes away from you. | |
| 4 | Still holding, push the left stick up/down. Find a size you like. | The game grows/shrinks around the middle of the table. | |
| 5 | Let go, walk around. | The game ignores the sticks only while you hold the grip. | |
| 6 | Quit the game and start it again. | Your height, turn and size are **remembered**. | |
| 7 | Hold the left grip and click the right stick; then set your favourite values again. | Back to defaults with a buzz; your values set again. | |
| 8 | Play normally for 10+ minutes, ideally into an area you **haven't visited before**. | Note roughly **when** you feel judder or a freeze (e.g. "entering Diagon Alley", "fighting"). Also: is Harry ever hidden behind walls for long? | |
| 9 | Notice any **dark edges** while playing. | Only when the table slides fast (catching up). Annoying or helpful? | |
| 10 | Click both sticks in and hold ½ s. | The table re-places in front of you, keeping your height/turn/size. | |
| 11 | Hold both grips and both triggers for 2 s; play a minute; swap back. | Buzz; walking stick changes sides. Which side do you prefer? | |
| 12 | Press **View** once while playing. | Tell me what it did, if anything. | |
| 13 | Comfort check. | Fine / slightly off / uncomfortable. | |
| 14 | Quit through the game's menu, headset off. | The game closes cleanly. | |

When you're done, tell me "**PLAYTEST-4 done**" plus anything odd. The mod now keeps this session's log, so I can match your judder notes to what the game was doing at that moment. This is the last hard-gate stage; after it we decide whether later stages keep the hard gate.
