# Changelog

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
