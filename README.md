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

**Dropped**
- First-person view, physics hands and full-body tracking: they don't suit this game (decision D-039).

The full plan, test results, bug list and decision log are in [`docs/`](docs/). Start with [`docs/PHASE_PLAN.md`](docs/PHASE_PLAN.md).

## Requirements

- The Steam version of the game (build 660), on Windows.
- Any VR headset that supports SteamVR. Tested on a Steam Frame and a Pimax Dream Air SLAM.
- To build: Visual Studio 2022 (C++) and CMake.

## Performance

- **NVIDIA RTX 4090:** flawless.
- **AMD Ryzen AI Max+ 395 (APU):** struggled to play at anything over 0.5 supersampling, the lowest setting.

## Install and uninstall

1. Download the zip from the [Releases page](https://github.com/dalekirkley/Lego-Harry-Potter-Years1-4-VR/releases) and extract all of it.
2. Double-click `Install.cmd`. Start SteamVR, then start the game from Steam.

`Uninstall.cmd` removes the mod and puts the game's own settings back. Saved games are not touched.

For developers: `tools\package.ps1` builds the zip, `tools\install.ps1` installs a built copy, and `tools\uninstall.ps1` also checks the game folder is back to stock. To load the mod without it doing anything, create an empty file named `lhpvr_safe_mode` in the game folder. Every setting is in `lhpvr.ini` there; [`config/schema.json`](config/schema.json) lists them all.

## VR options and buttons

### VR Options (pause menu > VR Options)

Left / right changes a value, A switches, B goes back. The standard value is in brackets.

| Option | Values | What it does |
|---|---|---|
| **Supersampling** | 0.5 to 2.5 (1.0) | Picture sharpness. Higher is sharper and harder on the graphics card. |
| **View Box** | 1.00 to 5.00 (2.50) | How much you see around the game camera's own picture before it fades to black. |
| **Free Camera** | Off / On (Off) | Off: you sit where the game's camera is. On: the world is a model on a table in front of you. |
| **Cutscenes** | Flat / 3D Movie (Flat) | How cutscenes and the intros play on the screen: flat, or with real depth. |
| **3D Strength** | 0.1 to 1.5 (1.0) | How strong the 3D Movie depth is. Lower it if your eyes tire. |
| **HUD And Controls** |  | Opens the second page. |
| **HUD** | On / Off (On) | The floating panel with studs, counters and prompts. |
| **HUD Distance** | 0.6 to 4.0 (1.4) | How far away the panel floats, in metres. |
| **HUD Size** | 0.4 to 4.0 (1.3) | How wide the panel is, in metres. |
| **Main Hand** | Left / Right (Left) | Which hand is your main hand. The left stick always walks. |
| **Return To Play Area** | On / Off (On) | Fades the view and shows a message when you lean too far from your spot. |
| **Reset To Defaults** |  | Puts every line of this menu back to standard. Asks once more first. |

### VR buttons

| To do this | Press |
|---|---|
| Recentre the view | Press both sticks in for half a second |
| Swap your main hand | Hold both grips and both triggers for two seconds (both controllers buzz; it is remembered) |
| Fast-forward a cutscene | Hold A (not in the intros, menus or loading screens) |
| Free Camera: height | Hold the left grip, right stick up / down |
| Free Camera: turn | Hold the left grip, right stick left / right |
| Free Camera: size | Hold the left grip, left stick up / down |
| Free Camera: reset all three | Hold the left grip, press the right stick in |
| Take a snapshot for a bug report | Hold the left grip, press the left stick in (about 70 MB each, in `lhpvr-logs`) |

Otherwise the controllers work as a gamepad. On Steam Frame controllers A, B, X, Y and Menu do what they say; with Main Hand on Left, the left d-pad is a second A/B/X/Y (down, right, left, up). On other controllers the main hand has A and B and the other hand has X and Y. The left grip is kept for the mod, so the game never sees it; on Steam Frame controllers use the left bumper instead.

## How it works

The mod is a `d3d9.dll` placed next to the game. It hooks the game's Direct3D 9 drawing and its camera, and draws each frame for one eye in turn. A separate 64-bit helper program, `lhpvr-host.exe`, hands the pictures to the headset through OpenXR.

## What this repository contains

Only the mod's own files. It never includes or redistributes any game files.

## Credits

- The Direct3D 9 → OpenXR bridge is based on [F.E.A.R. VR](https://github.com/DR-89/fear-vr) by DR-89 (MIT License).
- It uses [MinHook](https://github.com/TsudaKageyu/minhook) and the [OpenXR SDK](https://github.com/KhronosGroup/OpenXR-SDK).
- Details and licences are in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).

## Licence

The mod's own code is under the [MIT License](LICENSE).
