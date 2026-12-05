# Troubleshooting

Settings mentioned here are lines in `resources\userdata\perfect_dark.toml`. Close the game before editing it in Notepad.

## Setup

- **Extract the ZIP first.** Don't run `Perfect Dark.exe` from inside the ZIP.
- **"Windows protected your PC":** `Perfect Dark.exe` isn't digitally signed. Choose **More info**, then **Run anyway**.
- **The package is rejected:** choose the Perfect Dark game package itself, not a title update, save or theme. Only packages starting with `4287CC74` or `8292DB97` work. The reason is shown in the setup window and in `resources\runtime\logs\setup.log`.
- **A file in `resources\runtime` is missing:** the download is incomplete or something removed a file. Extract the whole ZIP again over the folder; your game data, saves and settings are kept.

## Graphics

- **Renderer problems:** if something looks wrong or the game won't start drawing, the Classic renderer of earlier versions (an emulated Xbox 360 graphics chip) is still there. Add `gpu_native = false` and start the game again; remove the line to go back to Plume.
- **Vulkan or DirectX 12:** switch under **Settings → Graphics → Graphics API**. If Vulkan can't run on your PC, the game says so and uses DirectX 12.
- **Only part of the picture shows after changing Render Scale:** set `pd_render_scale = "1"` (or delete that line), start the game again and please report it with your newest log.

## Smoothness on high refresh rate screens

The game runs at 60 frames a second. At 60, 120 or 240 Hz every frame is shown for the same time. At 144 or 165 Hz, 60 frames can't be spread evenly, which can look like a slight judder: turn on G-Sync or FreeSync if your screen has it, or set the screen to 120 Hz in Windows display settings while you play.

On a variable refresh rate screen you can also try:

```toml
present_pace_to_guest_vblank = true
present_pacing_offset_us = 9000
```

Frames are then shown exactly evenly spaced, at the cost of about half a frame more lag. It's off by default.

## A detailed log for stutter and multiplayer problems

For stutter, slowdowns, multiplayer lag or anything that comes and goes:

1. Close the game and open `resources\userdata\perfect_dark.toml` in Notepad.
2. Change `diagnostics = false` to `diagnostics = true` (add the line if it isn't there) and save.
3. Play until the problem has happened a few times, then close the game.
4. Attach the newest log from `resources\runtime\logs` to your [GitHub Issue](https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/issues/new/choose).
5. Set it back to `false` afterwards.

The detailed log records every slow frame and what the game was waiting on, how the game, the graphics card and the screen kept time, and in multiplayer the packet timing to each player.
