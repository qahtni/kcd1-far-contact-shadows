# Changelog

## 2.1.3 (2026-12-31)
- Windows installer: when the loader's license text or the uninstaller in the game folder is a link to a file elsewhere, the link is replaced and the other file stays as it is.
- Windows installer: a `version.dll` or `dinput8.dll` that is a link to a missing file is replaced. Before, the link stayed and the mod could fail to load.

## 2.1.2 (2026-12-30)
- Fixed: on a Mac (CrossOver with D3DMetal) the plugin did not find the graphics device, so only the simpler shadows of version 1.2 ran there.
- Fixed: on a Mac `LightShadows = 1` (contact shadows for torches and other lights, experimental) did nothing.
- Uninstallers: the copy in the game folder only works on that folder, never on another copy of the game. On Linux, Steam's settings stay when another Steam copy of the game still needs them, also one on a drive that is not connected, and the loader stays for plugins in a folder such as `Scripts`.
- Windows: when `mod_order.txt` cannot be read, it is left alone instead of being emptied.
- Installers: when a file of the mod in the game folder is a link to a file elsewhere (some mod managers do that), the link is replaced and the other file stays as it is. Not yet covered on Windows: the loader's license text and the copy of the uninstaller.

## 2.1.1 (2026-12-30)
- Fixed: Reset on the graphics settings page now also resets the Contact Shadows row (to Quality).
- Fixed: the row was missing when another mod had added rows to the same page first.
- Fixed: possible crashes while the plugin starts, alone or next to other plugins that hook the same functions. A second copy of the plugin now does nothing instead of running twice.
- Fixed: a choice made in the menu while another program has `KCDFarContactShadows.ini` open is saved later instead of getting lost. Files saved as UTF-16 are read, and `on` / `off` work as values.
- Fixed: thin things such as ropes cast shadows that were too thick in the first pixels of each block of 64.
- Fixed: at the Low shadow setting the shadows are off also when the menu row could not be added.
- Installers: Kingdom Come: Deliverance II is refused. Folders with special letters, percent signs or links work. A wrong folder given to the Windows installer no longer installs the mod into another copy of the game. The loader stays when a plugin in a subfolder still needs it. Steam is also found from another administrator account.
- Fixed: a setting changed in the file at the same moment as a choice in the menu could be lost, and a full disk could leave an incomplete settings file.
- Fixed: without the mod's own files in Mods (only the plugin installed) the game's shadows stay as they are. Views with a single sun shadow cascade get contact shadows too.
- Uninstallers: they delete only the files of this mod. A folder in Mods that also holds other files stays. Another version.dll of the same size is not replaced.
- Source: the work that all my KCD1 plugins share is in files of its own (`src/kcd_*.h`).

## 2.1 (2026-12-28)
- New, experimental and off by default: contact shadows for torches, candles and other point lights and spotlights, also for lights that have no shadows of their own. Set `LightShadows = 1` in `KCDFarContactShadows.ini` and start the game again. Not tested much yet, cost not measured.
- Fixed: settings in `KCDFarContactShadows.ini` could be replaced by the defaults if another program had the file open at that moment. Files with a UTF-8 mark or without a line break at the end are read and extended correctly, and very long files are never rewritten.
- Fixed: if the new shadow method could not draw for a while, the simpler fallback stayed until the next start of the game. The plugin now tries again.
- Fixed: a possible crash at the start, if the game used a function in the moment the plugin hooked it.
- Installers: a second copy of the mod in `Mods` is reported instead of leaving both active. The Linux installer really waits for Steam and the game to close, and handles several Steam accounts. A `mod_order.txt` with Linux line ends no longer gets the mod twice.
- The sun shadow shader is the same as in 2.0.

## 2.0 (2026-12-26)
- The contact shadows are now drawn with Bend Studio's method from Days Gone (Apache 2.0). It checks every pixel on the way to the sun instead of 12 or 24 points: finer and more complete shadows, no gaps.
- They cover the whole view instead of ending with the last sun shadow cascade at about 250 m, and fade out between 2.5 and 4 km.
- Thin blockers (ropes, sticks, wires) count as thin, so they no longer cast shadows as if they were thick. Shadows of single grass blades and leaves are softened by averaging, which replaces the fixed 80 % strength of the old method. The rules for tents and other hanging cloth are kept.
- Quality: shadows up to 124 pixels long. Performance: up to 60 pixels. Cost over Off at 4K (DLAA, RX 9070 XT), three places: Quality 0.50 to 0.80 ms per frame, Performance 0.34 to 0.53 ms.
- Fixed: `Thickness` never reached the shader in 1.2.0, because the game overwrites that constant.
- `KCDFarContactShadows.ini` has strength and thickness. Length, foliage, softness and edge fade went with the old method.
- If the plugin can't use the new method, the shader's own ray draws the shadows as in 1.2.0, and the log says so.

## 1.2.0 (2026-12-25)
- New row "Contact Shadows" in the advanced graphics settings, below Shadows: Off, Performance or Quality. It applies at once and also works next to the rows of the DLSS mod.
- New settings file `KCDFarContactShadows.ini` next to `KingdomCome.exe`: length, strength, thickness, foliage, softness, edge fade. Changes apply while the game runs.
- About half the GPU cost for the same shadows. Measured at 4K (DLAA, RX 9070 XT): Quality 0.19 to 0.24 ms per frame (142 instead of 146 fps in a village), Performance 0.08 to 0.12 ms.
- Shadows get a little lighter toward their far end, and fade out at the edges of the screen instead of popping.
- At the Low shadow setting, and with `r_ShadowsScreenSpace 0`, contact shadows are off again, as in the original game.
- No longer replaces `Engine/shadercache.pak`. A small plugin makes the game use the mod's shader instead, and searches the game's code for what it needs, so it does not depend on one exact build. The download is 0.6 MB instead of 18 MB.
- The installers find GOG, Epic and Xbox app copies of the game, and ask for the folder if they find nothing.
- Removing or disabling the mod no longer leaves the game without sun shadows.
- 2026-12-25, archive updated: the installer looks for `KingdomCome.exe` in every folder of `Bin`. With several it takes the one the store starts, not a copy or backup. GOG, Steam and Epic folders with special letters are found. The mod itself is unchanged.

## 1.0.2 (2026-11-06)
- Tents, awnings, laundry and other hanging cloth: no more dark wedges and lines on the cloth where the sun shines through it (for example inside a tent), and no dark line where a tent wall meets the floor. The sunlit side keeps its contact shadows.

## 1.0.1 (2026-11-05)
- Fixed a dark square around the sun when facing a low sun (sunrise, sunset), mostly at low resolutions such as the Steam Deck's, and dark bands on flat ground with a low sun from the side.

## 1.0 (2026-11-04)
- First release.
