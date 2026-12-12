# Texture packs for pack makers

How Perfect Dark XBLA PC Recomp reads texture packs, and how to make or tune one for it. For choosing and importing packs, see [Texture Packs & N64 Mode](../README.md#texture-packs--n64-mode) in the README.

## Supported packs

- **N64 PC port and Dabs Mod packs** (`ext_tex` packs, such as [Perfect Dark Plus HD](https://github.com/retro-foundry/Perfect-Dark-Plus-HD-Textures)) work as they are: pictures named by texture number in hexadecimal (`00C6.png`, `000f.jpg`), PNG or JPEG.
  - Pictures in the pack's own folder are drawn over the N64 textures and, where they fit, over the remastered ones.
  - Pictures in its `xbla` folder are drawn over the remastered textures first, including HD versions of the game's fonts.
  - Folders named after N64 model files (such as `PcaseZ`) are matched to those models' textures through your N64 ROM.
  - The N64 PC port's own font folders are left out, as this game doesn't use the N64 fonts.
  - A picture made for a texture of another shape is skipped, so a pack made for the N64 textures doesn't smear across the remaster's reworked surfaces.
- **N64 emulator HD packs** (Rice / GLideN64 hi-res naming, such as `Perfect Dark#1A2B3C4D#2#0#..._ciByRGBA.png`) are matched to the game's textures through your own N64 ROM, so they need it imported, and they are drawn over the N64 look.
- **Packs made from version 0.9.2's dump** (decimal numbers like `0123.png`, in `remastered` and `n64` folders) still work. A pack is read the newer way when it has an `xbla` folder (an empty one will do) or a picture whose number has a letter A-F in it.

A pack is drawn over the look it was made for, which the game works out from the pack's pictures. Only pictures (real PNG and JPEG files) and `.txt` / `.md` notes are copied when a pack is imported; nothing in a pack is ever run, and a `.zip` that would write outside its own folder is refused.

## Dumping the game's textures

**Settings → Graphics → Texture Packs → Texture Tools → Dump Game Textures...** lists the texture sources: Remastered, N64 (with your ROM imported) and every pack you have. Each is saved in its own folder under `resources\userdata\texture-dump`, in the same layout packs use:

- **Remastered:** every remastered texture as `ext_tex\xbla\<number>.png`
- **N64:** every N64 texture as `ext_tex\<number>.png`
- **A pack:** what the game takes from that pack, as `packs\<pack>\<number>.png` (and its `xbla` folder), with `dump-summary.txt` saying what was left out

Numbers are in hexadecimal and pictures are the right way up; files already there are left alone. The remastered dump takes about a minute. **Texture Tools → Open Texture Dump Folder** opens it.

Edit the pictures at any size up to 4096 x 4096 (PNG, or JPEG for pictures without transparency) and put them in a folder named after your pack: N64 textures at its top, remastered ones in its `xbla` folder. Textures a pack leaves out keep the game's own picture. A picture the game can't use (damaged, too large or the wrong shape) is skipped and named in the log.

To see which numbers a scene uses, set `pd_texture_dump = true` in `resources\userdata\perfect_dark.toml`: then only the textures the game draws are saved, as it draws them.

## pd-pack.txt

A text file named `pd-pack.txt` in the pack's folder (beside its pictures; in a `.zip`, in the pack's folder or above it) tunes the pack for this game. Lines starting with `#` are notes. Numbers are written as the pack names its pictures (hexadecimal in a pack named that way, decimal in a decimal one; `0x12A6` is always hexadecimal), several on one line separated by commas or spaces.

Switch off the remaster's reflections (the shine it adds to costumes, guns and floors) on chosen textures:

```
# Joanna's combat suit
no_reflection = 12A6
```

Keep the game's own picture for chosen textures, in both looks:

```
# this texture keeps the game's own picture
keep_original = 0123
```

The log says how many textures it read for each ("drawn without reflections", "keep the game's own picture").

## Reflection masks

`no_reflection` switches the shine off on every part of a model drawn with that texture. To keep it on some parts (say a costume's metal guards) and off others (its cloth), add a reflection mask instead: a picture named like the texture's with `-reflect` after the number, beside it (for Joanna's suit, `xbla\12A6-reflect.png`). It's white where the game may shine and black where it shouldn't, laid out like the texture's own picture (any size; a small one is fine). Each part of the model is drawn without reflections when most of it lies on black, and the log names each part it decides.

## Pictures for this game only

A picture named with `-xbla` after the number (`0046-xbla.png`, `xbla\12A6-xbla.png`) is read by this game alone. In the remastered look it replaces the plain picture for that number (the N64 look keeps the plain one). So a pack can carry fixes for this game's remastered look and still work unchanged in the N64 PC port and Dabs Mod. The log counts them ("pictures with -xbla used").

## Detail textures

A few N64 surfaces are drawn from two textures: the surface's own and a fine detail texture blended in close up. These are the dataDyne carpet (`0046`, with the carpet pile `0074`) and three of Grid's floors and walls (`0DA6`, `0DA8`, `0DA9`, also with `0074`). The remaster drew them from one texture with the detail built in, so the game draws a pack's `0074` into its picture for the surface, as the N64 does, in both looks. Leave `0074` out (or give `0046` the detail itself in the pack's `xbla` folder) to draw the surface's picture alone. The N64 look without a pack does the same with the ROM's own two textures.

## Without the menus

`Perfect Dark.exe --setup --unattended --n64-rom <file>` and `--texture-pack <.zip or folder>` do the same imports from the command line.
