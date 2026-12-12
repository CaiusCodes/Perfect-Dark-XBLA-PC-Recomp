PERFECT DARK XBLA PC RECOMP - LINUX (EXPERIMENTAL)
==================================================
Version @VERSION@

A native Linux build of Perfect Dark XBLA PC Recomp: the same game as the
Windows release, compiled for Linux. It runs without Proton or Wine. It is
experimental: tested on the Steam Deck (SteamOS 3.8). The Windows release also
runs under Proton if this build gives you trouble.

This download contains no original game program, artwork, music or other game
data. You supply your own legally obtained package.

IMPORTANT
---------

You need your own copy of Perfect Dark XBLA: the Xbox 360 package for

  Perfect Dark (Xbox LIVE Arcade)
  Xbox 360 Title ID: 584109C2
  Package file: 4287CC74C591DB37B577DAEA43BB6E51692D7A8E58 (the 2010
  release) or 8292DB976888C5DCD68C695F11B3DFED5F4512E858 (the re-release).
  Both carry the same game; other builds are refused.

The first time you start the game it checks the package and imports the game
data from it into this folder. After that the package is not needed any more.

Requirements:
  64-bit Linux with glibc 2.38 or newer (SteamOS 3.6+, current Arch / CachyOS,
  Fedora 39+, Ubuntu 24.04+), a Vulkan graphics driver (Mesa; NVIDIA is not
  tested), Python 3 for the first-time import and for updates, and curl for
  updates and Download Texture Packs (SteamOS and most desktops have both).

FIRST-TIME SETUP
----------------

1. Extract the download to a folder you can write to. You get one folder,
   "Perfect Dark".
   Tip: put your package file next to "Perfect Dark.sh", or in your Downloads
   folder (as it is, or in its 584109C2/000D0000 folders), and it is found
   automatically.
2. Run "Perfect Dark.sh" (double-click it, or from a terminal:
   ./"Perfect Dark.sh"). If the package was not found, a window asks you to
   pick it. You can also name it yourself:
     ./"Perfect Dark.sh" --package /path/to/4287CC74C591DB37B577DAEA43BB6E51692D7A8E58
   (the package file, a folder holding it, or a folder you extracted the
   package's files to with another tool: it is checked the same way).
3. The import takes a minute, then the game starts. From then on the script
   starts the game straight away.

To import again (a new copy of the package, or a broken import):
  ./"Perfect Dark.sh" --setup [package]

The extras the Windows setup offers (all cheats unlocked, 100% story
completion, all multiplayer content, Auto-Aim on, language) are lines in
resources/userdata/perfect_dark.toml: set pd_unlock_all_cheats,
pd_story_complete or pd_unlock_all_multiplayer to true there while the game
is closed. The language is in the game: Help & Options > Settings > Display
Interface > Language.

STEAM DECK
----------

In desktop mode: extract the download, run "Perfect Dark.sh" once to import
the game data, then in Steam choose Games > Add a Non-Steam Game to My Library,
click Browse, set the file type to "All files" and pick "Perfect Dark.sh".
Back in Game Mode it is in your library. Do not set a Proton version for it:
it is a Linux program.

The game runs at 60 frames per second. In Game Mode, setting the screen to
60 Hz in the Quick Access menu (Performance) gives the smoothest motion.
Frame Rate (Experimental) (Settings > Graphics) can show 90 pictures a second
on a Deck OLED (Display), with the game itself still at 60; it starts at 60.
The Windows build under Proton has less CPU time to spare on a Deck, so above
60 it can't always keep up; use this build for it.

On the Deck the right stick's response starts at 1.2 (Settings > Gamepad
Controls > Control Options > Stick Settings), for finer aiming near the
centre. Your own choice there is kept.

MULTIPLAYER
-----------

LAN and Direct Connect work as on Windows, and Linux, Steam Deck and Windows
players can play together, as long as everyone has the same version of the
game (older versions use other ports and can't see newer ones). The game uses
UDP ports 21000, 21001 and 3076. If your distribution runs a firewall
(firewalld, ufw), allow those ports for LAN play. Direct Connect over the
internet needs the host's router to forward them to the host's computer.

CONTROLS AND SETTINGS
---------------------

The same as on Windows: a controller works as on the Xbox; keyboard and mouse
are on by default (Settings > Keyboard & Mouse changes the keys). Graphics,
controls and the game's own options are in Help & Options > Settings. On
Linux the game always draws with Vulkan (Settings > Graphics > Graphics API is
Windows only).

On a Wayland desktop (KDE Plasma, GNOME, the Steam Deck's desktop mode) the
game draws through Wayland; elsewhere, and in Steam's Game Mode, through X11.
To choose yourself, start it with --video_driver=x11 (or wayland) after
./"Perfect Dark.sh"; in Steam, put --video_driver=x11 in the game's launch
options.

Texture packs (Settings > Graphics > Texture Packs > Import Texture Pack...)
use your desktop's file picker (kdialog on KDE and the Steam Deck's desktop,
zenity elsewhere). You can also put a pack's folder into
resources/texture-packs yourself.


UPDATES
-------

In the game, Help & Options > Settings > Check for Updates asks GitHub for a
newer release. Update now closes the game, downloads the Linux release, checks
it against GitHub's checksum, installs it and starts the game again (a window
shows the progress when zenity is installed, as on SteamOS). Only the program
files are replaced; your imported game data, saves, settings and texture packs
stay. The same from a terminal:
  ./"Perfect Dark.sh" --update
Or download the new release and extract it over this folder.

PLAYING THROUGH RECOMPLAUNCHER
------------------------------

The release carries recomplauncher.json, so RecompLauncher can set the game up
from your own package or a folder you extracted it to (it runs this folder's
setup for you, without a window), show a few of its settings and back up your
saves. Started from RecompLauncher, the game's own Check for Updates is off:
RecompLauncher installs new releases itself.

YOUR DATA
---------

Saves and settings are in resources/userdata (settings: resources/userdata/
perfect_dark.toml), the imported game data in resources/assets, logs in
resources/runtime/logs. Nothing is written outside this folder.

REPORTING ISSUES
----------------

https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/issues
Say that you use the Linux build, your distribution and graphics card, and
attach the latest log from resources/runtime/logs. For stutter, set
diagnostics = true in resources/userdata/perfect_dark.toml first.

Licences for the included open-source software are in the licenses folder.
The package importer (resources/runtime/extract_stfs.py) is under the GNU
General Public License version 3, like the Windows launcher's STFS reader
(licenses/LICENSE-Extract-STFS.txt); the game itself is a separate program.
