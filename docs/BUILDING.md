# Building from source

Perfect Dark XBLA PC Recomp builds on Windows.

## What you need

Git, CMake 3.25 or newer, Ninja, LLVM/Clang 18 or newer (installed in `C:\Program Files\LLVM`), Python 3, Visual Studio 2022 or newer with the C++ workload (for the Windows SDK and the Visual C++ runtime that releases ship) and Windows PowerShell, plus your own Perfect Dark package.

ReXGlue is the `rexglue-sdk` submodule, pinned to upstream v0.9.0. This project's changes to it are kept in `patches/rexglue.patch`, which CMake applies automatically when it configures; the Plume renderer and XenosRecomp (the `thirdparty` submodules) get theirs from `patches/plume.patch` and `patches/xenosrecomp.patch` the same way.

## Clone

ReXGlue's dependencies are nested deeply, so enable long paths when cloning, and keep the clone in a short folder path:

```powershell
git -c core.longpaths=true clone --recurse-submodules --shallow-submodules https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp.git
cd Perfect-Dark-XBLA-PC-Recomp
```

## Build

Extract your package into `game/`, generate the recompiled code from your own `default.xex`, then build the game:

```powershell
.\tools\Extract-STFS.ps1 -Path <your package> -OutputDir game
cmake --preset win-amd64-release
cmake --build --preset win-amd64-release --target perfect_dark_codegen
cmake --preset win-amd64-release
cmake --build --preset win-amd64-release
```

The `perfect_dark_codegen` step builds ReXGlue's code generator and translates `game/default.xex` into C++ in `generated/`; the second configure picks that code up. The generated code is derived from the game, so it is never committed (only the SDK boilerplate `generated/rexglue.cmake` is).

The port's changes to the game's own code are codegen hooks: `perfect_dark_config.toml` lists them and `src/perfect_dark_hooks.cpp` implements them. Never edit `generated/` by hand.

## Run

The game is built to `out/build/win-amd64-release/perfect_dark.exe`. To run it from there, link your extracted package in as its `assets` folder:

```powershell
New-Item -ItemType Junction -Path "out\build\win-amd64-release\assets" -Target game
```

Developer features are off by default. In `perfect_dark.toml` (beside the exe when run from the build folder):

- `diagnostics = true` writes the detailed log described in [Troubleshooting](troubleshooting.md);
- `enable_rexglue_menus = true` brings back ReXGlue's F-key menus (settings and network panels);
- `pd_dev_hotkeys = true` enables the developer diagnostics hotkeys.

## Release ZIP

`.\tools\Make-Release.ps1` (or `Make Release.bat`) builds the release ZIP, `out\release\Perfect-Dark-XBLA-PC-Recomp-v<version>.zip`. It holds one `Perfect Dark` folder with the launcher (`Perfect Dark.exe`, built from `packaging/launcher` by `packaging/Build-Launcher.ps1`), README, licences and `resources\runtime` (the game and its DLLs), and never any game data.

Before zipping it audits the folder: forbidden file types, a byte comparison against your extracted game, and a scan for personal paths. The version comes from the `VERSION` file. Keep the ZIP's name when publishing a release: Check for Updates looks for exactly that asset.
