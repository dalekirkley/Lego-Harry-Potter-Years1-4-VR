# LEGO Harry Potter: Years 1-4 VR

A work-in-progress mod that lets you play the original 2010 PC release of *LEGO Harry Potter: Years 1–4* (Steam, app 21130) in a VR headset. It's a fan project, not affiliated with the game's makers.

This is 100% vibecoded, using various skills such as REA, and the VR Conversion skill at https://github.com/bigbossafman/VR-Mod-Vibecoding-Wizard.

I tell Claude Code what I want, playtest, and direct the final user experience, AI does all the rest. If you don't like that, don't play it, its all cool, no harm no foul. :) This, and future Lego game conversions are for my own fun, and to scratch a gaming itch that nobody else was scratching, its far too niche for a commercial developer to care about doing these conversions.

There are two ways to see the game:

- **Game camera view** (the default): you sit where the game's own camera is and see the world in 3D around you. The camera moves as it does on a flat screen; your head can look and lean around it.
- **Table view**: the world is a LEGO diorama on a table in front of you, and you watch Harry from above. This is not ideal, as it can put your view outside boundaries and break a lot of the immersion, but its a fun option nonetheless.

You play with motion controllers that work as a gamepad. Cutscenes, menus and scripted events play on a flat 16:9 screen in VR.

## Status (December 2026)

Version 0.9.0. All planned stages are closed and the features have passed headset tests. A long playthrough from a new game and right-handed play have not been confirmed yet.

**Working, tested in the headset**
- Stereo 3D picture at the headset's refresh rate, with the stutter and judder fixed.
- Game camera view and table view: height, turn and scale settings, recentring, and a "Return To Play Area" fade.
- Areas the game never drew for its camera fade to black at the edge of your view (adjustable).
- Controllers as a virtual gamepad, left- or right-handed.
- Depth-of-field and motion blur switched off; adjustable picture size and supersampling.
- The 2D HUD (studs, counters, prompts) on a panel that follows where you look. Hearts and character faces are still at the edge of your view.
- A **VR Options** menu inside the game's pause menu: picture sharpness, view size, cutscene style and 3D strength, HUD panel, main hand, play area, reset.
- Hold A to fast-forward cutscenes.
- Cutscenes and the intros flat or as a 3D movie on the same screen, with adjustable 3D strength (pause menu > VR Options).
- Spell-target rings (the blue ring when you hold X, and the green rings on things you can use magic on) drawn on their target instead of floating in front of your eyes. They also stay put when you move your head (BUG-018).
- Hold-A fast-forward works in cutscenes, not in the opening intro, the menus or the loading screen.

**Not started yet**
- Edge smoothing (SMAA).
- A release download. The installer is built, but not published yet.

**Dropped**
- First-person view, physics hands and full-body tracking: they don't suit this game (decision D-039).

The full plan, test results, bug list and decision log are in [`docs/`](docs/). Start with [`docs/PHASE_PLAN.md`](docs/PHASE_PLAN.md).

## Requirements

- The Steam version of the game (build 660), on Windows.
- A SteamVR headset. It's developed on a Steam Frame with its wireless adapter.
- To build: Visual Studio 2022 (C++) and CMake.

## Install and uninstall

There's no release download yet. `tools\package.ps1` builds one: `dist\LegoHarryPotterVR-<version>.zip`, with `Install.cmd`, `Uninstall.cmd` and a guide. From a built copy:

- Install: `tools\install.ps1`
- Uninstall, put back the game's own settings and check the game is back to stock: `tools\uninstall.ps1`
- Safe mode (the mod loads but does nothing): create an empty file named `lhpvr_safe_mode` in the game folder.

Settings are in `lhpvr.ini` in the game folder. Every feature can be switched on or off there; [`config/schema.json`](config/schema.json) lists them all.

## How it works

The mod is a `d3d9.dll` placed next to the game. It hooks the game's Direct3D 9 drawing and its camera, and draws each frame for one eye in turn. A separate 64-bit helper program, `lhpvr-host.exe`, hands the pictures to the headset through OpenXR.

## What this repository contains

Only the mod's own files. It never includes or redistributes any game files.

## Credits

- The Direct3D 9 → OpenXR bridge is based on [F.E.A.R. VR](https://github.com/DR-89/fear-vr) by DR-89 (MIT License).
- It uses [MinHook](https://github.com/TsudaKageyu/minhook) and the [OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK).
- Details and licences are in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
