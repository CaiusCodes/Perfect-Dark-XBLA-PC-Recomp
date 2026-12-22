<div align="center">

# Perfect Dark XBLA PC Recomp

<img src="docs/screenshots/gameplay-rooftop.webp" alt="Joanna on a rooftop at night" width="100%">

A native Windows and Linux PC port of **Perfect Dark (2010)**, the Xbox 360 remaster by Rare and 4J Studios.

Up to 4K and **60 FPS**, keyboard and mouse controls, switchable remastered and N64 graphics, and LAN multiplayer.

### [Download&nbsp;for&nbsp;Windows](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest) &nbsp;·&nbsp; [Download&nbsp;for&nbsp;Linux](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest)

<em>Requires your own copy of Perfect Dark XBLA.<br>No original game files or assets are included.</em>

Free and open-source.

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/caiuscodes)

</div>

## Features

### Graphics & Performance

- **Plume renderer:** draws the game natively with DirectX 12 (the default) or Vulkan; Vulkan on Linux
- **Resolution:** 1280 x 720 up to 3840 x 2160, fullscreen or windowed
- **Render scale:** 1x, 2x or 3x the Xbox's 1280 x 720
- **Upscaling and sharpening:** AMD FSR 1 upscaling and adjustable sharpness (AMD CAS)
- **Frame rate:** 60 FPS with improved frame pacing, V-Sync and an FPS counter
- **Frame Rate (Experimental):** 90, 120, 144, 240, Unlimited or your screen's refresh rate, with in-between pictures for smoother motion, while the game itself still runs at 60, so gameplay and network play are unchanged (60 by default)
- **Colour & Effects:** Vivid Colours, Black Level, Gamma, Bloom, and Shield Shimmer to leave out the red flicker around shielded characters
- **Square crosshair:** optionally draw the crosshair and aiming box as tall as they are wide, instead of stretched across 16:9
- **Camera Bob:** switch off the bobbing while you walk for a steady view
- **Graphics switch:** swap between two looks on the fly with **G** or D-pad Down: the remaster, the original N64 look or an HD texture pack
- **Instant settings:** most graphics settings apply at once; Render Scale and Graphics API restart the game

### Controls & Quality of Life

- **Keyboard and mouse:** raw mouse input, adjustable sensitivity and fully rebindable keys, including Mouse 4 and Mouse 5
- **Scale with Zoom:** mouse look slows down while zoomed in, by the zoom, as the game does for a controller (on by default)
- **Crouch keys:** hold Ctrl for the half crouch and Z for the full crouch, or choose Toggle or the original single key
- **Mouse menu navigation:** point, click and scroll through the menus
- **Mouse-steered gadgets:** the CamSpy, the hoverbike and the Slayer's guided rocket
- **Dynamic input prompts:** on-screen tips show your keyboard keys when no controller is connected
- **Controller support:** Xbox controllers with the original console controls, with vibration you can switch off
- **Stick Settings:** dead zone and response curve for each stick, for finer aiming (on a Steam Deck the right stick starts at 1.2)
- **Advanced Control:** the options from Rare's 2010 Xbox 360 update: Legacy, Southpaw, Swap Triggers, Secondary Fire Reset, Lock Sight and Aim Sensitivity
- **N64 explosions:** explosions last as long as on the N64, as in Rare's 2010 update
- **Native PC settings menus:** Graphics, Display Interface, Keyboard & Mouse, Gamepad Controls and Start-Up pages inside the game's own Settings menu
- **Skippable cutscenes:** with the mouse or a controller
- **Start-up options:** leave out the Game Info screen, any of the logos and the intro film; move the "Press START" prompt into the black bar or hide it; hide the version number; go to the main menu when the intro film ends
- **Subtitle options:** cut-scene subtitles centred in the black bar below the picture, and speaker colours matched in brightness for easier reading
- **Five languages:** English, French, German, Italian and Spanish
- **Local achievements and leaderboards:** all 20 achievements, and your own times and scores, kept on your PC
- **Built-in updates:** check for and install new versions from the game, on Windows and Linux
- **Portable installation:** saves and settings stay in the game folder

### Extras

- **Unlocks at setup:** all cheats, 100% story completion and all multiplayer content
- **Auto-Aim:** an option at setup; new players then start with it on, as on the Xbox
- **Bodies Stay:** optional; defeated guards stay where they fell in the solo missions and co-op
- **Start Armed:** optional; in Combat Simulator everyone spawns holding the match's first weapon

### Multiplayer

- **Combat Simulator:** up to 8 players over LAN or Direct Connect, and up to 12 with Simulants
- **Split-screen:** up to 4 players on one PC
- **Co-Operative and Counter-Operative:** 2 players
- **Cross-platform:** Windows, Linux and Steam Deck players play together, on the same version of the game; 0.9.3b, 0.9.3a and 0.9.3 also play together (Direct Connect over the internet needs UDP ports 21000, 21001 and 3076 forwarded to the host)
- **Virtual LANs:** works with Radmin VPN, ZeroTier, Tailscale and Hamachi
- **Synchronised music:** every player hears the host's track

## Texture Packs & N64 Mode

Everything is under **Settings → Graphics → Texture Packs**. Both need Plume, the default renderer.

- **Texture Pack 1 / Texture Pack 2:** each can be Remastered, N64 or any texture pack you have installed. Press **G** (or D-pad Down during play) to switch between them at any time, with no restart.
- **Download Texture Packs...:** download the Perfect Dark Plus HD packs from inside the game. Only pack versions approved for this game version can be downloaded, each checked against a checksum built into the game.
- **Import Texture Pack...:** one file picker for your own N64 Perfect Dark ROM (PAL or NTSC-U, any byte order), a texture pack's `.zip` or folder, or pictures named by texture number.
- **N64 mode:** draws the N64's textures, characters, guns, props, level rooms, skies, star fields and water from your ROM. The HUD, fonts and menus keep their current look, and in a network match each player can use either look.
- **HD texture packs:** packs made for the N64 PC port load as they are, including the [Perfect Dark Plus HD](https://github.com/retro-foundry/Perfect-Dark-Plus-HD-Textures) packs. N64 emulator HD packs (Rice / GLideN64 hi-res naming) work too. PD Ultimate Plus HD and XBLA Plus HD also cover what the remaster redrew (characters, guns and more); PD Forever Plus HD and the compact (Quest) packs cover the N64's textures, so those things keep the remaster's look with them.

No N64 game data is included: N64 mode only reads the ROM you import, and texture packs are their makers' work. Making your own pack? See [Texture packs for pack makers](docs/texture-packs.md).

| Remastered | N64 (from your own ROM) |
| --- | --- |
| ![Carrington Institute, remastered](docs/screenshots/switch-institute-remastered.webp) | ![Carrington Institute, N64 look](docs/screenshots/switch-institute-n64.webp) |
| ![dataDyne rooftop in Defection, remastered](docs/screenshots/switch-defection-remastered.webp) | ![dataDyne rooftop in Defection, N64 look](docs/screenshots/switch-defection-n64.webp) |
| ![Joanna in the Extraction lift, remastered](docs/screenshots/switch-joanna-remastered.webp) | ![Joanna in the Extraction lift, N64 look](docs/screenshots/switch-joanna-n64.webp) |

## Screenshots

<table>
  <tr>
    <td width="50%"><img src="docs/screenshots/gameplay-cassandra.webp" alt="Cassandra De Vries on the dataDyne rooftop"></td>
    <td width="50%"><img src="docs/screenshots/combat-simulator-match.webp" alt="A Combat Simulator match"></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/perfect-menu.webp" alt="The Perfect Menu"></td>
    <td width="50%"><img src="docs/screenshots/title-logo.png" alt="The Perfect Dark title logo"></td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/screenshots/combat-simulator-lobby-host.webp" alt="Hosting a Combat Simulator match"></td>
    <td width="50%"><img src="docs/screenshots/combat-simulator-lobby-joined.webp" alt="Joined to a Combat Simulator match"></td>
  </tr>
</table>

## Download & Installation

1. Download the Windows ZIP or the Linux `linux-x86_64.tar.gz` from the [latest release](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest) and extract the **Perfect Dark** folder anywhere you can write to (on Windows, not Program Files).
2. Run `Perfect Dark.exe` on Windows or `Perfect Dark.sh` on Linux.
3. Select your Xbox 360 Perfect Dark package. On Windows, drag it into the setup window or choose **Browse Package**. On Linux, a package next to the script or in Downloads is found automatically; otherwise a window asks for it. A folder you extracted the package's files to with another tool works too.
4. On Windows, choose your options (fullscreen, desktop shortcut, unlocks, Auto-Aim, language and saves folder) and click **Play**. On Linux the game starts once the import is done.

The first launch imports the game from your package. It only happens once, and the package isn't needed afterwards.

**To reopen setup:** on Windows, hold **Shift** while launching `Perfect Dark.exe`. On Linux, run `./"Perfect Dark.sh" --setup` to import again.

Playing on a Steam Deck? See [Steam Deck setup](docs/steam-deck.md).

<img src="docs/screenshots/setup.png" alt="The Windows setup window" width="420">

### System Requirements

- **Windows:** Windows 10 or 11 (64-bit) with a DirectX 12 or Vulkan compatible graphics card
- **Linux (experimental):** 64-bit with glibc 2.38 or newer (SteamOS 3.6+, current Arch / CachyOS, Fedora 39+, Ubuntu 24.04+), a Vulkan driver, Python 3 for the import and updates, and curl for updates and texture pack downloads
- **CPU:** a processor with AVX2 (Intel Core 4th generation, AMD Ryzen or newer)
- **Game:** your own Perfect Dark XBLA package (Title ID `584109C2`). Supported packages start with `4287CC74` (original release) or `8292DB97` (re-release)

## Controls

Open the PC settings from the main menu under **Help & Options → Settings**. Keys and mouse buttons can be customised under **Settings → Keyboard & Mouse**, where **Crouch Keys** also chooses Hold, Toggle or One Key, and Xbox controllers use the original console controls, with extra options under **Settings → Gamepad Controls**.

<details>
<summary><b>Default keyboard and mouse controls</b></summary>

<br>

| Key | Action |
|---|---|
| W, A, S, D | Move |
| Mouse | Look / aim |
| Left Click | Fire / select |
| Right Click | Aim / back |
| Middle Click | Zoom |
| E | Use / activate |
| R | Reload |
| F | Secondary fire |
| Q (hold) | Weapon menu |
| Mouse Wheel | Next / previous weapon |
| Ctrl | Crouch (half, while held) |
| Z | Full crouch (while held) |
| Tab | Objectives |
| G | Switch graphics (Texture Pack 1 / Texture Pack 2) |
| Esc | Pause / back |

</details>

## Updates

Use **Help & Options → Settings → Check for Updates**. **Update now** downloads, verifies and installs the new version on Windows and Linux, and keeps your game data, saves and settings. On Linux it needs Python 3, and `./"Perfect Dark.sh" --update` does the same from a terminal. See the [release notes](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases) for what changed.

## Known Limitations

- The Linux version is experimental: NVIDIA graphics and distributions other than SteamOS and CachyOS are untested.
- Some multiplayer setups haven't been tested yet.
- Vulkan hasn't been fully tested on AMD and Intel graphics cards on Windows.
- N64 mode is tested with the PAL and NTSC-U (1.0 and 1.1) ROMs. The Japanese ROM is accepted but untested, and with it only the N64 textures are drawn.
- Windows SmartScreen may warn about the unsigned executable. Download only from the official release page.
- Windows Firewall may ask for permission for network multiplayer.

## Reporting Issues

Every launch writes a log to `resources\runtime\logs` (`resources/runtime/logs` on Linux). If the game crashed on Windows, a `crash-*.dmp` file is written beside it.

[Open a GitHub Issue](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/issues/new/choose), describe what happened and attach your newest log (and the crash file, if there is one). Nothing is ever sent automatically.

Stutter, multiplayer lag, or something else isn't working? See [Troubleshooting](docs/troubleshooting.md).

## Building from Source

**Windows:** you'll need Git, CMake, Ninja, LLVM/Clang 18 or newer, Python 3, Visual Studio 2022 or newer and your own Perfect Dark package. The game's code is generated from your own `default.xex` at build time.

**Linux:** the same steps with the `linux-amd64-release` preset, clang 20 and the development packages SDL needs.

Step-by-step instructions are in [Building from source](docs/BUILDING.md).

## Development & Credits

- [ReXGlue](https://github.com/rexglue/rexglue-sdk) by Tom Clay and contributors – Xbox 360 static recompilation SDK (BSD 3-Clause), including code derived from [Xenia](https://xenia.jp).
- [Plume](https://github.com/zolaware/plume) by renderbag and contributors – The rendering library behind the native renderer (MIT).
- [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) – Translates the game's shaders on your PC with Microsoft's DirectX Shader Compiler (MIT).
- [Velocity](https://github.com/hetelek/Velocity) – The STFS package reader (`packaging/launcher/stfs.cpp`, `tools/Extract-STFS.ps1` and `tools/extract_stfs.py`) is derived from it and licensed under the GPL-3.0, so the Windows launcher (`Perfect Dark.exe` in the release root) and the Linux importer are distributed under the GPL-3.0; the game itself is a separate program.
- [Perfect Dark decompilation](https://github.com/n64decomp/perfect_dark) – Its names and documentation of the N64 game helped map this version's code (used as a reference; no code was copied).
- [parabolee](https://github.com/parabolee) of Retro Foundry – Testing every texture pack build, the texture mapping between the N64 PC port and this version, and the [Perfect Dark Plus HD](https://github.com/retro-foundry/Perfect-Dark-Plus-HD-Textures) packs.

This project's own code is released under The Unlicense (see [LICENSE](LICENSE), which also lists what it doesn't cover). ReXGlue, Plume, XenosRecomp and their third-party libraries keep their own licences; see [packaging/licenses](packaging/licenses).

---

*Perfect Dark is the property of its respective rights holders. This is an independent fan project and is not affiliated with or endorsed by Microsoft, Rare or 4J Studios.*
