# Far Contact Shadows - Expanded Screen Space Shadows

A mod for **Kingdom Come: Deliverance** (1.9.8), by mrtaxerman.

The game's contact shadows (screen-space sun shadows) stop after about 3 m. This mod draws them over the whole view, from the grass at your feet to the forest on the horizon, with the method Bend Studio made for Days Gone.

**Download:** [Releases](../../releases/latest) or [Nexus Mods](https://www.nexusmods.com/kingdomcomedeliverance/mods/2455). How it works: [HOW-IT-WORKS.md](HOW-IT-WORKS.md). Changes: [CHANGELOG.md](CHANGELOG.md).

## What it changes

- Contact shadows everywhere in view. They fade out between 2.5 and 4 km.
- Every pixel on the way to the sun is checked, so the shadows are fine and have no gaps.
- Grass and foliage cast and receive them, and thin things such as ropes and sticks cast thin shadows.
- Tents, awnings and laundry have no dark wedges where the sun shines through the cloth.
- No game file is replaced. A small plugin draws the shadows.

## Settings and cost

Settings > Advanced Graphics Settings > **Contact Shadows** (below Shadows). It applies at once.

| | Shadows | Cost at 4K DLAA, RX 9070 XT |
|---|---|---|
| Off | the game's own, about 3 m | |
| Performance | whole view, shorter (up to 60 pixels) | 0.3 - 0.5 ms per frame (about 2 - 3 % at 60 fps) |
| Quality | whole view, longer (up to 124 pixels) | 0.5 - 0.8 ms per frame (about 3 - 5 % at 60 fps) |

Strength and thickness are in `KCDFarContactShadows.ini` next to `KingdomCome.exe` (made at the first start). Changes apply while the game runs. To get the defaults back, delete the file and start the game again.

### Torches and candles (experimental, off by default)

Set `LightShadows = 1` in `KCDFarContactShadows.ini` and start the game again. Torches, candles and other point lights and spotlights then cast contact shadows too, also the many lights that have no shadows in the original game. This has not been tested much and its cost has not been measured, so please report what looks wrong. After that restart you can switch it off and on while the game runs.

Optional lines for the same file:

| Line | Meaning | Default |
|---|---|---|
| `LightKinds` | 1 = only lights with shadows of their own, 2 = only lights without, 3 = both | 3 |
| `LightLength` | longest shadow in metres | 0.5 |
| `LightStrength` | how dark, 0 to 1 | 1 |
| `LightDistance` | how far from the camera, in metres | 30 |

## Requirements

- Game version 1.9.8. Tested with the Steam version on Windows and Linux. The installer also finds GOG, Epic and Xbox app copies, which I can't test: please tell me if it works.
- Steam Deck / Linux: Proton 9.0 or newer. With Proton 8 or older the game can't build the new shader and shows no sun shadows.
- Not compatible with other mods that replace `ShadowMaskGen.cfx`.

## Install

- **Windows:** extract the archive anywhere and double-click `Install-Windows.bat`. If it can't find the game, it asks for its folder: the one with `Bin`, `Data` and `Engine`. Paste the path, or drag the folder onto `Install-Windows.bat`.
- **Vortex:** install and enable the mod, then right-click it > Open in File Manager and double-click `Install-Windows.bat`.
- **Steam Deck / Linux:** Desktop Mode, exit Steam, open a terminal in the extracted folder and run `bash Install-Linux-SteamDeck.sh`. For a game in an unusual place add its folder: `bash Install-Linux-SteamDeck.sh "/path/to/KingdomComeDeliverance"`. In Heroic or Lutris, set the environment variable `WINEDLLOVERRIDES` to `version=n,b` for the game yourself.

**Updating:** run the new installer. Coming from 1.0 - 1.0.2 it also puts the original shader cache back.

**By hand,** in the game folder:
1. Create `Mods\FarContactShadows` and copy `mod.manifest` and the `Data` folder into it.
2. Copy `install\KCDFarContactShadows.asi` and `install\version.dll` next to `KingdomCome.exe`: `Bin\Win64`, on Epic `Bin\Win64MasterMasterEpicPGO`.
3. If `Mods\mod_order.txt` exists, add `FarContactShadows` on a new line.
4. Linux: set the launch option `WINEDLLOVERRIDES="version=n,b" %command%`.

## Uninstall

In the game folder, double-click `FarContactShadows-Uninstall.bat` (Windows) or run `bash FarContactShadows-Uninstall.sh` (Steam Deck / Linux). With Vortex, remove the mod in Vortex afterwards.

By hand: delete `KCDFarContactShadows.asi`, `.ini` and `.log`, `Mods\FarContactShadows` and its line in `mod_order.txt`. Delete `version.dll` / `dinput8.dll` only if no other `.asi` mod is left. If there is an `Engine\shadercache.pak.original` (from versions 1.0 to 1.0.2), delete `Engine\shadercache.pak` and give the `.original` its name back, or the sun shadows are missing.

## Good to know

- The first start after installing builds the new shader once.
- At the Low shadow setting the game turns contact shadows off, also with this mod.
- Works together with my [DLSS mod](https://github.com/qahtni/kcd1-dlss).
- "Verify integrity" on Steam does not turn the mod off.

## Reporting a problem

Attach `KCDFarContactShadows.log` from the folder with `KingdomCome.exe`. If that file is missing, the plugin was not loaded: please say so, with your store and Windows or Proton version.

## Building from source

The repo holds no game files. `build.sh` reads the stock shader from your own copy of the game, compiles the plugin and builds the release archive:

```
FXC=fxc_lite.exe UAL_DLL=dinput8.dll UAL_LICENSE=LICENSE ./build.sh "/path/to/KingdomComeDeliverance"   # writes ./build/FarContactShadows-2.1.2.7z
```

Needs Python 3, 7-Zip (`7z`), mingw-w64, wine, `fxc_lite.exe` (built from `tools/compat/fxc_lite.c`) and two files of [Ultimate ASI Loader v10.0.2](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.0.2) ([THIRD_PARTY.md](THIRD_PARTY.md)). With game 1.9.8 the mod pak is byte-identical to the published one, and the script prints that check.

| Path | What |
|---|---|
| `src/make_sss_mod.py` | Patches the stock `ShadowMaskGen.cfx`: far-reaching contact shadow function, all cascades, foliage settings. Every replacement must match the stock text exactly once. |
| `src/make_compat.py` | Float-only copies of the stock helpers so Proton's shader compiler can build the shader, plus the 1.0.1 low-sun fix (`ownsurface=1`) and the 1.0.2 cloth fixes (`nocloth=1 speckeys=1 decalkeys=1 clothblock=1`). Writes the mod pak. |
| `src/make_live.py` | The 1.2.0 changes: live settings from the plugin, less work per pixel, softer shadow ends, fade at the screen edges, and the game's own contact shadows for Off. |
| `src/make_far.py` | The 2.0 changes to the shader: the thickness setting works, and a pass past the last cascade for the case that Bend's method can't be used. |
| `src/bend/` | Bend Studio's method, changed for Direct3D 11 and this game (Apache 2.0). `bend_dxbc.h` holds the compiled shaders, because Proton's compiler can't build the source; `build_bend.sh` makes it with Microsoft's compiler. |
| `src/lights/`, `src/lights_run.h` | Contact shadows for torches and other local lights. `build_lights.py` makes the changed lighting shaders from your own copy of the game; `lights.hlsli` is the added part. |
| `src/kcd_farcontact.c`, `src/build_plugin.sh` | The plugin: start, and following the settings while the game runs. |
| `src/fcs_shader.h`, `src/fcs_pass.h`, `src/fcs_menu.h`, `src/fcs_settings.h` | What the plugin adds: the game compiles the mod's sun shadow shader instead of using its two precompiled ones, the sun shadow pass gets the settings and Bend's shadows, the row in the graphics settings, the settings file. |
| `src/kcd_*.h` | Work that all my KCD1 plugins share: log, settings file, finding the game's code, hooks, menu page. |
| `release/` | Installers, uninstallers, the archive README, `build_release.sh`, and tests for the installers on fake game folders. |
| `tools/compat/` | Compiler test bench: builds every shader permutation with Microsoft's compiler and each Proton vkd3d-shader version ([README](tools/compat/README.md)). |
| `tools/media/` | Scripts for the Nexus banner, thumbnail and comparison GIFs. They draw text in the game's menu font, read from your own `Data/GameData.pak` (`Libs/UI/gfxfontlib_glyphs.gfx`); the font is not in this repo. |

## License

The code in this repository is released into the public domain under [The Unlicense](LICENSE): do whatever you want with it.

The mod changes Warhorse Studios' `ShadowMaskGen.cfx` and `TiledDeferredShadingCS` (CRYENGINE). These shaders stay the property of their owners and are not covered by the Unlicense. `src/bend/` is Bend Studio's work under the Apache License 2.0, with changes. Ultimate ASI Loader is MIT-licensed ([THIRD_PARTY.md](THIRD_PARTY.md)).
