# Open questions

Ask in batches at natural pauses. Each has a default assumed if unanswered.

### Q-001 — Will you play solo or with a second player (local co-op)?
Why: co-op changes how the table follows (two characters, possible split screen).
Default: solo first; co-op handled by framing both players, split screen disabled if possible.

### Q-002 — Is the exe 32-bit D3D9 (not D3D9Ex)? — ANSWERED (static)
Answer 2026-12-08: 32-bit x86; calls Direct3DCreate9 only (no Ex). Final confirmation when our proxy loads.

### Q-003 — Does the game read XInput gamepads? — ANSWERED (static)
Answer 2026-12-08: imports xinput1_3 (and DirectInput8). Confirm in Stage 3 when a virtual pad moves Harry.

### Q-004 — Keep SteamVR at 72 Hz or try 90 Hz?
Why: higher is smoother but wireless adds load. Ask after the first stereo test.
Default: 72 Hz.

### Q-005 — Where are the save games? — ANSWERED
Answer 2026-12-08: `%APPDATA%\WB Games\LEGO® Harry Potter™\SavedGames\Slot1\`. Backed up after PLAYTEST-0; `tools\backup_saves.ps1` repeats it.
Why: back them up before camera hooks. Internal: find on disk.
Default: find it ourselves.
Note 2026-12-08: game launched; settings live in `%APPDATA%\WB Games\LEGO® Harry Potter™\`. No save yet — back up after PLAYTEST-0 (user starts a New Game there).

### Q-006 — Switch the PC's OpenXR runtime from Pimax to SteamVR?
Why: the PC currently sends all OpenXR apps to the Pimax runtime, but the Steam Frame runs through SteamVR. The mod would reach the wrong VR software. It's a system-wide setting — it also affects other OpenXR games (anything you play on a Pimax headset).
Default: yes, switch to SteamVR (SteamVR → Settings → OpenXR → "Set SteamVR as OpenXR runtime"). The mod will also log which runtime it reached at startup.

### Q-007 — OK to change Steam's update setting for LEGO Harry Potter to "only update when I launch it"? — ANSWERED (done by you; appmanifest AutoUpdateBehavior=1, checked 2026-12-08)
Why: pins the game version (buildid 660) so a surprise update can't break the mod. It's currently "always keep updated".
Default: yes — you do it in Steam (game → Properties → Updates).
