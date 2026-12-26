# Far Contact Shadows - Expanded Screen Space Shadows

A mod for **Kingdom Come: Deliverance** (1.9.8), by mrtaxerman.

The game's sun screen-space shadows (contact shadows) only run in the nearest sun shadow cascade and fade out after about 3 m. This mod draws them over the whole view, with the method Bend Studio made for Days Gone, and lets grass and foliage receive them.

## Changes

- Contact shadows for everything in view, fading out between 2.5 and 4 km, instead of the first 3 m.
- Every pixel on the way to the sun is checked. Thin blockers (ropes, sticks, wires) cast thin shadows, and shadows of single grass blades and leaves are softened.
- Grass and foliage receive them. Tents and other hanging cloth have no dark wedges where the sun shines through.
- Only the sun shadow shader (`ShadowMaskGen.cfx`) is changed; the plugin draws the shadows into the game's sun shadow mask.
- Off, Performance and Quality in the game's graphics settings, and more in an ini file.

How it works, and why it needs a small plugin: [HOW-IT-WORKS.md](HOW-IT-WORKS.md).

## Download

Get `FarContactShadows-2.0.7z` from [Releases](../../releases) or [Nexus Mods](https://www.nexusmods.com/kingdomcomedeliverance/mods/2455). It holds the mod, the plugin with its loader, and the installers.

## Install

**Windows**
1. Extract the archive anywhere, for example to Downloads.
2. Double-click `Install-Windows.bat` in the extracted folder.

The installer finds the game by itself on Steam, GOG, Epic and the Xbox app. If it doesn't, it asks for the game folder: the one that holds `Bin`, `Data` and `Engine`. Paste its path, or drag the folder onto `Install-Windows.bat`.

**Vortex**
1. Install and enable the mod in Vortex (Vortex adds it to `mod_order.txt`).
2. In Vortex, right-click the mod > Open in File Manager, and double-click `Install-Windows.bat`. It leaves the mod files to Vortex and only installs the plugin.

**Steam Deck / Linux**

Needs Proton 9.0 or newer (Steam's default Proton is fine). With Proton 8 or older the game can't build the new shadow shader and shows no sun shadows.
1. Switch to Desktop Mode and extract the archive anywhere, for example to Downloads.
2. Right-click an empty spot in the extracted folder > Open Terminal Here, type `bash Install-Linux-SteamDeck.sh` and press Enter.

It finds the game in every Steam library (SD card included, also Flatpak Steam) and GOG/Epic copies in Heroic and `~/Games`. For a game somewhere else, add its folder: `bash Install-Linux-SteamDeck.sh "/path/to/KingdomComeDeliverance"`

On Steam the installer also makes Proton load the plugin (close Steam when it asks). In Heroic or Lutris, add the environment variable `WINEDLLOVERRIDES` with the value `version=n,b` to the game yourself.

**By hand (no script)**

In the game folder (Steam: right-click the game > Manage > Browse local files; it holds Bin, Data, Engine and Mods):
1. Create `Mods\FarContactShadows` and copy `mod.manifest` and the `Data` folder into it.
2. Copy `install\KCDFarContactShadows.asi` and `install\version.dll` next to `KingdomCome.exe`: `Bin\Win64`, on Epic `Bin\Win64MasterMasterEpicPGO`.
3. If `Mods\mod_order.txt` exists, add `FarContactShadows` on a new line.
4. Linux: set the launch option `WINEDLLOVERRIDES="version=n,b" %command%`.

The first start after installing builds the new shadow shader once. To check, open `KCDFarContactShadows.log` next to `KingdomCome.exe`: it says `stock shader refused`.

**Updating from 1.0 - 1.0.2:** run the new installer. It also puts the original `Engine\shadercache.pak` back, which those versions replaced.

## Settings

In the game: Settings > Advanced Graphics Settings > **Contact Shadows** (below Shadows). It applies at once.

| | Shadows | Cost at 4K (DLAA, RX 9070 XT) |
|---|---|---|
| Off | about 3 m, the game's own contact shadows | |
| Performance | whole view, up to 60 pixels long | 0.34 - 0.53 ms per frame |
| Quality | whole view, up to 124 pixels long | 0.50 - 0.80 ms per frame |

`KCDFarContactShadows.ini` next to `KingdomCome.exe` (made at the first start) has strength and thickness. Changes apply while the game runs; delete the file to get the defaults back.

## Tested on

| Game | State |
|---|---|
| Steam 1.9.8, Windows | tested in game |
| Steam 1.9.8, Linux (Proton) | tested in game |
| GOG 1.9.8 | shader files identical to Steam's; not tested in game |
| Epic, Xbox app / Game Pass | not tested |

The plugin searches the game's code for what it needs instead of using fixed addresses. If it can't find it, it changes nothing, the game keeps its normal sun shadows, and the log says so.

## Uninstall

In the game folder, double-click `FarContactShadows-Uninstall.bat` (Windows), or run `bash FarContactShadows-Uninstall.sh` (Steam Deck / Linux). With Vortex, remove the mod in Vortex afterwards. The loader stays if another `.asi` plugin still uses it.

By hand: delete `KCDFarContactShadows.asi`, `.ini` and `.log` (and `version.dll` / `dinput8.dll` if no other `.asi` mod is left), `Mods\FarContactShadows` and its line in `mod_order.txt`.

## Notes

- Made for game version 1.9.8. No game files are replaced, so "Verify integrity" does not turn the mod off.
- Not compatible with other mods that replace `ShadowMaskGen.cfx`.
- At the Low shadow setting the game turns contact shadows off, also with this mod.

## Building from source

The repo holds no game files. `build.sh` reads the stock shader from your own copy of the game, compiles the plugin and builds the release archive:

```
UAL_DLL=dinput8.dll UAL_LICENSE=LICENSE ./build.sh "/path/to/KingdomComeDeliverance"   # writes ./build/FarContactShadows-2.0.7z
```

Needs Python 3, 7-Zip (`7z`), mingw-w64 and two files of [Ultimate ASI Loader v10.0.2](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.0.2) ([THIRD_PARTY.md](THIRD_PARTY.md)). With game 1.9.8 the mod pak is byte-identical to the published one, and the script prints that check.

| Path | What |
|---|---|
| `src/make_sss_mod.py` | Patches the stock `ShadowMaskGen.cfx`: far-reaching contact shadow function, all cascades, foliage settings. Every replacement must match the stock text exactly once. |
| `src/make_compat.py` | Float-only copies of the stock helpers so Proton's shader compiler can build the shader, plus the 1.0.1 low-sun fix (`ownsurface=1`) and the 1.0.2 cloth fixes (`nocloth=1 speckeys=1 decalkeys=1 clothblock=1`). Writes the mod pak. |
| `src/make_live.py` | The 1.2.0 changes: live settings from the plugin, less work per pixel, softer shadow ends, fade at the screen edges, and the game's own contact shadows for Off. |
| `src/make_far.py` | The 2.0 changes to the shader: the thickness setting works, and a pass past the last cascade for the case that Bend's method can't be used. |
| `src/bend/` | Bend Studio's method, changed for Direct3D 11 and this game (Apache 2.0). `bend_dxbc.h` holds the compiled shaders, because Proton's compiler can't build the source; `build_bend.sh` makes it with Microsoft's compiler. |
| `src/kcd_farcontact.c`, `src/build_plugin.sh` | The plugin: keeps the game from using its two precompiled sun shadow shaders, so it compiles the mod's. Adds the row to the graphics settings and hands the settings to the shader. |
| `release/` | Installers, uninstallers, the archive README, `build_release.sh`, and tests for the installers on fake game folders. |
| `tools/compat/` | Compiler test bench: builds every shader permutation with Microsoft's compiler and each Proton vkd3d-shader version ([README](tools/compat/README.md)). |
| `tools/media/` | Scripts for the Nexus banner, thumbnail and comparison GIFs. They draw text in the game's menu font, read from your own `Data/GameData.pak` (`Libs/UI/gfxfontlib_glyphs.gfx`); the font is not in this repo. |

## License

The code in this repository is released into the public domain under [The Unlicense](LICENSE): do whatever you want with it.

The mod changes Warhorse Studios' `ShadowMaskGen.cfx` (CRYENGINE). That shader stays the property of its owners and is not covered by the Unlicense. `src/bend/` is Bend Studio's work under the Apache License 2.0, with changes. Ultimate ASI Loader is MIT-licensed ([THIRD_PARTY.md](THIRD_PARTY.md)).
