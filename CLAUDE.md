# LEGO Harry Potter: Years 1–4 — Tabletop VR mod

Read this first, every session.

## Who you're working with
- The user does **not** code (self-rated "none"), has never modded a game, and has no mod loader. You do all technical work: install tools, build, launch, read logs, commit. Explain each step's purpose in one plain sentence, gloss technical terms on first use, and give a recommended default for any decision.
- The user is the only one who can wear the headset. Protect their headset time: run every no-headset check first.
- End every message with **exactly one** clear next action for the user.
- They can wear the headset for hours, but keep each playtest script under 15 items.

## How we work
- If the `vr-mod-vibecoding-wizard` skill is available, load it and follow it. This project was set up with it (setup wizard, game research and framework research are done).
- Mode: **agentic** (Claude Code on the user's PC, Windows). Planning happened in a claude.ai chat; everything decided there is in `docs/`.
- Gate: **hard** for every stage (stop after each stage, hand over a playtest, wait for results). Stages 0–4 used it; the user chose to keep it after Stage 4 (D-031).
- On session start, read `docs/PHASE_PLAN.md` (status board + current stage), `docs/QUESTIONS.md`, open sev-1/sev-2 in `docs/BUGS.md`, and the last 3 entries of `docs/DECISIONS.md`. Then tell the user in two sentences where things stand.
- Post the status board (format in PHASE_PLAN.md) at every gate, on resume, and when asked "where are we".
- Every feature gets an on/off flag in `config/schema.json`. Never write "confirmed" in TARGET_PROFILE.md until the game visibly reacted.
- Git: commit at the end of each feature (flag name in the message); tag each gate (`stage-N-pass`).

## Safety
- Before the first headset test, tell the user: stop at the first sign of feeling warm, sweaty, or dizzy; don't push through; wait an hour. Nausea = sev-1 bug.
- Never modify files in the game folder without a backup. Never redistribute game files.
- No anti-cheat or online play exists for this game (offline + local co-op only).

## Key facts (details in docs/TARGET_PROFILE.md)
- Game: original 2010 Steam release, app 21130, `E:\SteamLibrary\steamapps\common\LEGO Harry Potter\LEGOHarryPotter.exe`. Direct3D 9 (assumed), 32-bit (assumed).
- Headset: Steam Frame + Steam Frame controllers, wireless adapter, SteamVR 2.19.6, 72 Hz. GPU RTX 4090.
- Design: **Tabletop** view (world as a model in front of a seated player), not first-person. Left-handed default, switchable.
- Build path (D-002): own mod, reusing the MIT-licensed d3d9 bridge / 64-bit OpenXR host architecture from DR-89/fear-vr, with attribution.
