# Target profile

Every entry is **confirmed** (seen with our own eyes / the game reacted) or **assumed**.

## User and setup (confirmed 2026-12-08 unless noted)
| Item | Value | State |
|---|---|---|
| Game | LEGO Harry Potter: Years 1–4, original 2010 PC release, Steam app 21130 | confirmed (21130_install.vdf) |
| Install path | `E:\SteamLibrary\steamapps\common\LEGO Harry Potter\` | confirmed |
| Executable | `LEGOHarryPotter.exe`, 14,950,400 bytes | confirmed |
| Data | `GAME.DAT` … `GAME6.DAT` (TT Games DAT archives) | confirmed |
| Installed | Fresh install, 2026-12-08, no mods | confirmed (file times) |
| Updates | Steam buildid **660**; AutoUpdateBehavior = 0 ("always keep updated") — user to switch to "only update when launched" | read from appmanifest 2026-12-08 |
| Exe SHA-256 | `6EE3DC4C3062972545F9FF4C3F6707E5D493A42E8E15FAF1452ABBE509854B00` (FileVersion 1.0.0.0). All game-file hashes + exe copy in `backups/stock-buildid-660/` (git-ignored) | read from file 2026-12-08 |
| Active OpenXR runtime | **Pimax** (`C:\Program Files\Pimax\Runtime\PiOpenXR_64.json`), both 64- and 32-bit registry keys — NOT SteamVR. Must switch to SteamVR before Stage 2 (see Q-006) | read from registry 2026-12-08 |
| SteamVR install | `C:\Program Files (x86)\Steam\steamapps\common\SteamVR` | read from disk |
| Game settings / saves | Game settings: `%APPDATA%\WB Games\LEGO® Harry Potter™\pcconfig.txt` (+ `CachedShaders\`). Saves: `SavedGames\Slot1\GAME1.LEGO®_Harry_Potter™SaveGameData` (~390 KB) in the same folder. Back up with `tools\backup_saves.ps1` | confirmed 2026-12-08 |
| First launch | Steam ran one-time DirectX + VC++ x86 redist setup (made a System Restore point) | observed 2026-12-08 |
| Build tools | Python 3.12.10 present. Git, CMake, Visual Studio Build Tools, OpenXR SDK all **missing** | checked 2026-12-08 |
| Other mods | None | confirmed by user (fresh install) |
| OS | Windows (x64) | confirmed |
| GPU | NVIDIA GeForce RTX 4090 (24 GB), driver 621.x; iGPU Intel UHD 770 | confirmed (steamsysinfo) |
| CPU / RAM | Recent Intel desktop (12th–14th gen, inferred from UHD 770); RAM unknown | assumed |
| Headset | Valve Steam Frame ("Deckard MP", `frame_hmd`) | confirmed (vrhw_steamvr.vdf) |
| Controllers | Steam Frame controllers (`frame_controller`, "Roy_Left/Right") | confirmed |
| Connection | Steam Frame Wi-Fi adapter → SteamVR vrlink driver | confirmed |
| Runtime | SteamVR 2.19.6; active OpenXR runtime should be SteamVR — verify and log at startup | assumed |
| Refresh | 72 Hz, render target 2480×2480 per eye | confirmed (vrserver.txt) |
| Anti-cheat / online | None; offline single-player + local co-op | confirmed (game research) |
| Code comfort | None | confirmed by user |
| Modding experience | None; no mod loader | confirmed by user |
| Headset session length | Hours | confirmed by user |
| Gate mode | Hard, initially | confirmed by user |
| Unwanted features | None — everything on, switchable | confirmed by user |
| Posture | Seated | confirmed by user |
| Handedness | Left default, must be switchable | confirmed by user |
| View | **Tabletop** (not first-person) | confirmed by user |

## Engine and runtime
| Item | Value | State |
|---|---|---|
| Engine | TT Games in-house engine (Nu2 lineage, NTT era) | assumed |
| Graphics API | Direct3D 9 (non-Ex): exe references `d3d9.dll` + `Direct3DCreate9`, no `Direct3DCreate9Ex`; also `d3dx9` | read from exe (static) — confirm when proxy loads |
| Bitness | 32-bit (PE machine 0x014C) | read from PE header (static) |
| Other imports | `xinput1_3` (XInput), `DINPUT8` (DirectInput8Create), `dsound`, XAudio. No `steam_api` (no Steamworks DRM) | read from exe (static) |
| Entry method | `d3d9.dll` proxy in game folder: game loads ours from its own folder, calls `Direct3DCreate9(sdk=32)` once at start-up | **confirmed** 2026-12-08 (PLAYTEST-0: marker visible in game) |
| D3D device | Fullscreen 1024×768 (game default), X8R8G8B8 (fmt 21), 1 back buffer, DISCARD swap, no MSAA, 120 Hz, immediate present (vsync off). Flags 0x50 = HARDWARE_VERTEXPROCESSING + **PUREDEVICE**. Back buffer is the bound render target at Present; GetViewport works | log-verified 2026-12-08 |
| Game graphics toggles (pcconfig.txt) | FSAA 0, BloomEnabled, DoFEnabled, MotionBlurEnabled, SpeedBlurEnabled, WaterDistortionEnabled, LensFilterEnabled, SSAOEnabled 0, ShadowsEnabled… — useful for Stage 2 (turn off single-view post effects) | read from file |
| Camera | Third-person follow camera; scripted cameras in cutscenes/boss fights; known to swing wildly in platforming | assumed |
| View/projection source | unknown — find via frame capture / names | — |
| Input | Keyboard/mouse + gamepad (XInput expected) | assumed |
| Save location | unknown — find and back up before Stage 1 | — |
| Known issues | Crash in first level with FSAA on → turn FSAA off (PCGamingWiki) | assumed |

## Game dossier (from research)
- Third-person LEGO action-adventure, up to 2 players local co-op (drop-in, split-screen in later LEGO games — check here).
- Hubs: Leaky Cauldron / Diagon Alley, Hogwarts castle hub; story levels across Years 1–4; Gringotts bonus levels.
- Mechanics touching the camera: spell targeting (spell wheel, levitation of objects with purple spell), building LEGO piles, character switching, flying (brooms, Buckbeak), swimming (Black Lake), climbing, minigames, boss fights with fixed cameras, short pantomime cutscenes (no dialogue), loading screens, stud collection.
- UI: hearts, stud counter, character portraits, spell wheel, pause menu, map/hub menus, Wiseacres cheat-code entry screen, level select.
- Modding landscape: DAT archives open with QuickBMS `ttgames.bms`; TT Games modding community exists (rockraidersunited, LEGO modding Discord). No prior VR mod found for this game.

## Hook points (fill in as confirmed — note how each was found)
| What | Where | How found | State |
|---|---|---|---|
| `Direct3DCreate9` | our proxy export (ordinal 37) | game imports it from d3d9.dll by name | **confirmed** (PLAYTEST-0) |
| `IDirect3D9::CreateDevice` | vtable slot 16, MinHook | standard COM layout | **confirmed** (Present hook depends on it) |
| `IDirect3DDevice9::Present` | vtable slot 17, MinHook | standard COM layout | **confirmed** — marker drawn here was visible (PLAYTEST-0). ~1000 fps in menus, uncapped |
| `IDirect3DDevice9::Reset` | vtable slot 16, MinHook | standard COM layout | installed; never called yet (no resolution change/alt-tab seen) — unverified |
