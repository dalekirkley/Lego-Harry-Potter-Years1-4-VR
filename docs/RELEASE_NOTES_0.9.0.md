Play the original 2010 PC release of *LEGO Harry Potter: Years 1-4* in VR. This is an early version of a fan-made mod, not affiliated with the game's makers. No game files are included: you need your own copy from Steam.

**Stop at the first sign of feeling warm, sweaty or dizzy.** Take the headset off and wait an hour.

### What you get

- The game world in stereo 3D, from the game's own camera or as a model on a table.
- Motion controllers, left- or right-handed.
- Cutscenes on a big screen, flat or as a 3D movie.
- A VR Options menu inside the game's pause menu.

### Performance

- **NVIDIA RTX 4090:** flawless.
- **AMD Ryzen AI Max+ 395 (APU):** struggled to play at anything over 0.5 supersampling, the lowest setting.

### You need

- The Steam version of the game (app 21130, build 660), started once without the mod.
- Windows 10 or 11, SteamVR, and a SteamVR headset. Made and tested on a Steam Frame; other headsets should work but have not been tried.

### Install

1. Download `LegoHarryPotterVR-0.9.0.zip` below and extract the whole zip.
2. Double-click `Install.cmd`.
3. Start SteamVR, then start the game from Steam.

`Uninstall.cmd` removes the mod and puts the game's own settings back. Saved games are not touched.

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

### Known problems

- The game stops whenever another window comes to the front on the PC. Click the game's window and it goes on.
- The game has crashed twice, probably while closing with "Exit To Windows".
- Hearts and character faces are at the edge of your view, not on the HUD panel.
- The controllers do not rumble.
- A long playthrough from a new game, and right-handed play, have not been confirmed yet.

### Credits

Built on the Direct3D 9 to OpenXR bridge from [F.E.A.R. VR](https://github.com/DR-89/fear-vr) by DR-89 (MIT). Uses MinHook and the OpenXR SDK. The mod is under the MIT License.
