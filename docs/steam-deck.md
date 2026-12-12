# Steam Deck setup

The Linux release runs natively on the Steam Deck: no Proton or Wine. It's tested on SteamOS 3.8. Set it up once in desktop mode, then play in Game Mode.

## Set up in desktop mode

1. Download the Linux `linux-x86_64.tar.gz` from the [latest release](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest) and extract it. You get one folder, **Perfect Dark**.
2. Put your Perfect Dark package next to `Perfect Dark.sh` or in your Downloads folder (as it is, or in its `584109C2/000D0000` folders) and it's found automatically. Otherwise a window asks for it.
3. Run `Perfect Dark.sh` (double-click it). The import takes about a minute, then the game starts. Close it.
4. In Steam, choose **Games → Add a Non-Steam Game to My Library**, click **Browse**, set the file type to **All files** and pick `Perfect Dark.sh`.

Back in Game Mode it's in your library. Don't set a Proton version for it: it's a Linux program.

## Playing in Game Mode

- The game runs at 60 frames a second. Setting the screen to 60 Hz in the Quick Access menu (Performance) gives the smoothest motion.
- **Settings → Graphics → Frame Rate (Experimental)** can show 90 pictures a second on a Deck OLED (Display), with the game itself still at 60; it starts at 60. The Windows build under Proton has less CPU time to spare on a Deck and can't always keep up above 60: use the Linux build for it.
- The right stick's response starts at 1.2 on the Deck, for finer aiming near the centre. Change it under **Settings → Gamepad Controls → Control Options → Stick Settings**; your own choice is kept.
- The extras the Windows setup offers (all cheats, 100% story completion, all multiplayer content) are lines in `resources/userdata/perfect_dark.toml`: set `pd_unlock_all_cheats`, `pd_story_complete` or `pd_unlock_all_multiplayer` to `true` while the game is closed. The language is in the game, under **Help & Options → Settings → Display Interface → Language**.

## Updates

**Help & Options → Settings → Check for Updates → Update now** closes the game, installs the new version (a window shows the progress) and starts it again. Your imported game, saves, settings and texture packs stay.

## Multiplayer

LAN and Direct Connect work with Windows and other Linux players, as long as everyone has the same version of the game.
