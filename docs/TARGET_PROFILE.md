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
| Game graphics toggles (pcconfig.txt) | FSAA 0, BloomEnabled, DoFEnabled, MotionBlurEnabled, SpeedBlurEnabled, WaterDistortionEnabled, LensFilterEnabled, SSAOEnabled 0, ShadowsEnabled… — read once at game start, before Direct3DCreate9. `DoFEnabled 0` turns depth of field off, `MotionBlurEnabled 0` stops the blur pass (D-013/D-014) | DoFEnabled: **confirmed** 2026-12-12 (frame grabs ~2× sharper); MotionBlurEnabled: **confirmed** 2026-12-12 (previous-camera uploads 15/frame → 0); Vibration: assumed (the game has not asked for rumble yet) |
| Camera | Third-person follow camera; scripted cameras in cutscenes/boss fights; known to swing wildly in platforming | assumed |
| View/projection source | Game build 660 (fixed addresses, no ASLR). D3D row-vector, row-major matrices. Function `BuildView(float out[16], const float camWorld[16])` at exe 0x9368F0 (cdecl) turns a camera's world matrix into its view matrix; the game then computes viewProj = view × proj (via d3dx9) from that result. "Current camera" globals: view 0x010D46F0, viewProj 0x010D4730 (+copy 0x010D4770), projection 0x010D47B0 (record layout view +0x00, viewProj +0x40/+0x80, proj +0xC0, copied in by 0x9E3C43). Camera records are heap objects (address changes every run). BuildView runs 10–26×/frame — the **HUD's 3D portraits/hearts use it too**. Rule (camera dumps in title, menus, loading, cutscene, gameplay, 2026-12-09): HUD cameras have an *unrotated* world matrix within 2 units of the origin; every other call in the frame is a render pass of the one scene camera (same matrix, except one pass pushed 0.52 units forward along the view). Shaders: viewProj always c0, vs_view c5, world c39 (registers hold transposed matrices). Projection near = 0.01 | found 2026-12-08 by hardware watchpoints at runtime (the exe is SteamStub-encrypted on disk, D-005) |
| Active character | World matrix (rows: right, up, forward, position) at exe **0x00F1E02C**, copy at 0x00F1E06C (game build 660). Follows character switching. Minifig = 0.42 units tall, 0.2 wide → 0.1 m/unit = real LEGO size. Zero until the first gameplay frame (title/intro) | **confirmed** 2026-12-09 — found with `dev.mem_scan` (walk-and-filter), table visibly followed Harry |
| Spell-target ring (BUG-018) | Drawn in the HUD layer: after the 3D world and its glow passes the game clears depth+stencil (`Clear` flags 6, no rects), then draws HUD pieces with the scene camera (HUD plane at view z 1.01–1.07). Target rings: flat textured squares (DIP, 2 triangles, world c39, same 2048x1024 DXT5 sheet as other HUD sprites) at view z 0.92–0.99 depending on the camera, a big ring (size 0.160) and a small one shrinking 0.15 -> 0.054 as it locks on, spinning ~1.25 degrees per game frame; both eyes' rings sit at one world point ~1 unit away. Level-start progress panel: flat squares at 0.932–0.949 (sizes 0.021, 0.085, 0.206, not spinning), 3D icons 0.93–0.97. c0..c3 in the HUD layer = the scene's view-projection How it is placed (measured 2026-12-15, D-044): the game projects the target with the previous frame's camera (in VR: the other eye, headset lens) and draws the ring at that screen spot in front of its own camera through its own lens (tan 0.605 x 0.340); the spell-charge meter (size 0.085, not spinning) is a fixed on-screen gauge | **confirmed** 2026-12-15: moving that draw's world matrix moved the visible ring (test lift raised it above Harry's head in both eye pictures) |
| Pause menu (immediate-mode menus) | Menu table at exe 0xE18C48, 28-byte rows indexed by menu id (`+0` id, `+4` init, `+8` draw, `+0xC` control); pause = id 4: draw 0x4F1A30, control 0x4F16C0 (all cdecl, arg = menu object, the pause one at 0xF4C9E0). Draw adds entries every frame with `AddItem(menu, text)` 0x77A3C0 (→ line printer 0x62C5B0); text from `GetText(id)` 0x7B5950 (Resume 0x21, Options 0x22, Extras 0x24, Quit Game 0x26/0x2D/0x36). The last entry's AddItem returns to 0x4F1D7D. Menu fields: +0x0A cursor (int16), +0x0E first line, +0x12 last line, +0x34/+0x3C chosen line, +0x64 "A pressed" this frame, +0x8C lines added. Control works out which entry was chosen by repeating the draw's conditions with a counter. A line is highlighted only when the game's own call order is kept | **confirmed** 2026-12-14: a "VR Options" entry added before Quit Game shows, highlights and opens our rows; Quit Game still asks "Quit Game?" (D-038) |
| Camera object layout | Pointer passed to BuildView as `camWorld`: +0x00 world matrix (rows right, up, forward, position); +0x40 vertical FOV in radians (0.656 default); +0x44 0; +0x48 height/width (0.5625); +0x4C near 0.14; +0x50 far 55; +0x60.. frustum/culling data; +0x170 view (BuildView `out`); +0x1B0/+0x1F0 viewProj; +0x230/+0x270 proj. The game does not rewrite the FOV every frame (we restore it). Writing FOV/aspect zooms the whole scene, writing only the projection zooms only characters | **confirmed** 2026-12-09 (stereo lens via +0x40/+0x48 shown in frame grabs) |
| Input | Keyboard/mouse + gamepad via XInput (xinput1_3, ~200–2000 polls/s). Movement is relative to the game camera: stick up = camera forward, right = camera right | **confirmed** (injected stick moved Harry along the camera heading) |
| Focus | The game **pauses (main thread sleeps) when its window loses focus**; clicking it resumes | confirmed 2026-12-09 |
| Save location | `%APPDATA%\WB Games\LEGO® Harry Potter™\SavedGames\` (+ pcconfig.txt alongside) — backed up with `tools\backup_saves.ps1` | confirmed (Q-005) |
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
| `BuildView` (camera world → view) | exe 0x9368F0, MinHook, code bytes checked first (16-byte signature) | watchpoints on the main camera record's view → writer eip 0x936955/0x936987 inside this function; callers 0x97F2AD / 0x97F48D | **confirmed** 2026-12-08 — `camera.debug_raise` = 2 lifted the camera into the Leaky Cauldron ceiling beams; 0 put it back exactly (screenshots by Claude, windowed). Game did not fight the change. 2026-12-09: whole tabletop view drawn through it, scene fully drawn (culling follows) |

| Steam Frame controllers in OpenXR | SteamVR 2.19.7 offers `XR_VALVE_frame_controller_interaction` → `/interaction_profiles/valve/frame_controller` (left: stick, d-pad, View, bumper; right: stick, A/B/X/Y, Menu, bumper; both: trigger, grip). Without it they appear as `khr/generic_controller` with 2 buttons per hand | profile chosen by SteamVR: confirmed 2026-12-12 (host log); buttons: headset check pending |
