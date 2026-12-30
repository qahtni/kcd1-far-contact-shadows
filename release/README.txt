FAR CONTACT SHADOWS 2.1.3
Expanded Screen Space Shadows
Kingdom Come: Deliverance (1.9.8)
Author: mrtaxerman

The game's sun screen-space shadows (contact shadows) only run in the
nearest sun shadow cascade and fade out after about 3 m. This mod draws them
over the whole view, from the grass at your feet to the forest on the horizon,
with the method Bend Studio made for Days Gone. Grass and foliage cast and
receive them.

FILES IN THIS ARCHIVE
- mod.manifest, Data\FarContactShadows.pak: the mod (modified ShadowMaskGen
  shader).
- install\KCDFarContactShadows.asi: the plugin. It draws the contact shadows,
  and keeps the game from using its two precompiled sun shadow shaders, so the
  game builds the modded one.
- install\version.dll: Ultimate ASI Loader 10.0.2 by ThirteenAG (MIT
  license, included). It loads the plugin.
- install\Bend-Studio-SSS-LICENSE.txt: license of the shadow method.
- Install-Windows.bat, Uninstall-Windows.bat
- Install-Linux-SteamDeck.sh, Uninstall-Linux-SteamDeck.sh
  Plain text: open them in a text editor to see exactly what they do.

INSTALL (WINDOWS)
1. Extract the archive anywhere, for example to Downloads.
2. Double-click Install-Windows.bat in the extracted folder.
The installer finds the game by itself on Steam, GOG, Epic and the Xbox app.
If it doesn't, it asks for the game folder: the one that holds Bin, Data and
Engine. Paste its path, or drag the folder onto Install-Windows.bat.

INSTALL WITH VORTEX
1. Install and enable the mod in Vortex (Vortex adds it to mod_order.txt).
2. In Vortex, right-click the mod > Open in File Manager, and double-click
   Install-Windows.bat. It leaves the mod files to Vortex and only installs
   the plugin.

INSTALL ON STEAM DECK / LINUX
1. Switch to Desktop Mode and extract the archive anywhere, for example to
   Downloads.
2. Right-click an empty spot in the extracted folder > Open Terminal Here,
   type
     bash Install-Linux-SteamDeck.sh
   and press Enter.
It finds the game in every Steam library (SD card included, also Flatpak
Steam) and GOG/Epic copies in Heroic and ~/Games. For a game somewhere else,
add its folder:
  bash Install-Linux-SteamDeck.sh "/path/to/KingdomComeDeliverance"
On Steam it also makes Proton load the plugin: close Steam when it asks. In
Heroic or Lutris, add the environment variable WINEDLLOVERRIDES with the
value version=n,b to the game yourself.
Needs Proton 9.0 or newer (Steam's default Proton is fine). With Proton 8 or
older the game can't build the new shadow shader and shows no sun shadows.
To check: right-click the game > Properties > Compatibility.

UPDATING
Run the new installer. Coming from 1.0, 1.0.1 or 1.0.2 it also puts the
original Engine\shadercache.pak back, which those versions replaced.

INSTALL BY HAND (NO SCRIPT)
To open the game folder: in Steam, right-click Kingdom Come: Deliverance >
Manage > Browse local files. It holds Bin, Data, Engine and Mods.
1. In the game folder, create Mods\FarContactShadows (create Mods first if
   it is not there) and copy mod.manifest and the Data folder into it.
2. Copy install\KCDFarContactShadows.asi and install\version.dll next to
   KingdomCome.exe: Bin\Win64, on Epic Bin\Win64MasterMasterEpicPGO.
3. If Mods\mod_order.txt exists, add FarContactShadows on a new line.
4. Linux: set the launch option WINEDLLOVERRIDES="version=n,b" %command%
   If there are launch options already, keep them and put
   env WINEDLLOVERRIDES=version=n,b directly in front of %command%.

SETTINGS
In the game: Settings > Advanced Graphics Settings > Contact Shadows (below
Shadows): Off, Performance or Quality. It applies at once.
- Off: the game's own contact shadows (about 3 m).
- Performance: shadows up to 60 pixels long.
- Quality: shadows up to 124 pixels long.
Strength and thickness are in KCDFarContactShadows.ini next to KingdomCome.exe
(made at the first start). You can edit it while the game runs. To get the
defaults back, delete it and start the game again. Length, Foliage, Softness and
EdgeFade from 1.2.0 have no effect any more.
Experimental, off by default: LightShadows = 1 gives torches, candles and other
point lights and spotlights contact shadows too, also lights without shadows of
their own. Start the game again after changing it to 1. Not tested much yet:
please report what looks wrong.

DOES IT WORK?
The first start after installing builds the new shadow shader once. Then open
KCDFarContactShadows.log next to KingdomCome.exe:
- "stock shader refused" and, once you are in the game, "Bend: ready": the mod
  is active.
- "using the shader's ray": the new method is not possible there, the shadows of
  version 1.2 are used instead. Please post the log on the mod page.
- "this build of the game is not supported": the plugin did not find what it
  needs. Nothing was changed. Please post the log on the mod page.
- No such file: the loader did not start. Windows: run the installer again.
  Linux: check the launch option above.
Tested in game with the Steam version 1.9.8 on Windows and on Linux (Proton).
GOG, Epic and the Xbox app are supported by the installer but not tested in
game yet.

UNINSTALL
In the game folder, double-click FarContactShadows-Uninstall.bat (Windows), or
run
  bash FarContactShadows-Uninstall.sh
(Steam Deck / Linux). Uninstall-Windows.bat / Uninstall-Linux-SteamDeck.sh in
the extracted archive do the same. With Vortex, remove the mod in Vortex
afterwards. The loader stays if another .asi plugin still uses it.
By hand: delete KCDFarContactShadows.asi, .ini and .log (and version.dll / dinput8.dll if no
other .asi mod is left), Mods\FarContactShadows and its line in mod_order.txt.
If there is an Engine\shadercache.pak.original (from versions 1.0 to 1.0.2), delete
Engine\shadercache.pak and give the .original its name back, or the sun shadows are missing.

GOOD TO KNOW
- No game files are replaced, so "Verify integrity" does not turn it off.
- Does not work together with other mods that replace ShadowMaskGen.cfx.
- At the Low shadow setting the game turns contact shadows off, also with this
  mod.

CHANGES
2.1.3
- Windows installer: when the loader's license text or the uninstaller in the
  game folder is a link to a file elsewhere, the link is replaced and the
  other file stays as it is.
- Windows installer: a version.dll or dinput8.dll that is a link to a missing
  file is replaced. Before, the link stayed and the mod could fail to load.
2.1.2
- Fixed: on a Mac (CrossOver with D3DMetal) only the simpler shadows of
  version 1.2 ran, and LightShadows = 1 did nothing.
- Uninstallers: the copy in the game folder only works on that folder. On
  Linux, Steam's settings stay when another Steam copy of the game needs them.
- Windows: a mod_order.txt that cannot be read is left alone.
- Installers: links to files elsewhere are replaced, not written through.
2.1.1
- Fixed: Reset on the graphics settings page now also resets the Contact
  Shadows row.
- Fixed: the row is also there when another mod adds rows to the same page.
- Fixed: possible crashes while the plugin starts, alone or next to other
  plugins. A second copy of the plugin does nothing instead of running twice.
- Fixed: a choice made in the menu while another program has the settings file
  open is saved later. Files saved as Unicode (UTF-16) are read.
- Fixed: thin things such as ropes cast shadows that were too thick in places.
- Installers: Kingdom Come: Deliverance II is refused, folders with special
  letters and percent signs work, a wrong folder no longer installs the mod
  into another copy of the game, and the loader stays when a plugin in a
  subfolder still needs it.
- Fixed: a change in the settings file at the same moment as a choice in the
  menu could be lost.
- Uninstallers: they delete only the files of this mod. A folder in Mods that
  also holds other files stays.
2.1
- New, off by default: contact shadows for torches, candles and other lights
  (LightShadows in the settings file, see SETTINGS).
- Fixed: settings could be lost if another program had the settings file open.
  Files saved with a UTF-8 mark are read correctly.
- Fixed: after a longer interruption the shadows stayed in the simpler fallback
  until the next start of the game.
- Installers: a second copy of the mod in Mods is reported, the Linux installer
  really waits for Steam and the game to close, and mod_order.txt with Linux
  line ends no longer gets the mod twice.
2.0
- New shadow method, by Bend Studio (Days Gone). It checks every pixel on the
  way to the sun: finer and more complete shadows, no gaps.
- Contact shadows cover the whole view instead of ending with the sun shadows
  at about 250 m. They fade out between 2.5 and 4 km.
- Thin things such as ropes, sticks and wires no longer cast shadows as if they
  were thick. Shadows of single grass blades and leaves are softened.
- Fixed: the thickness setting had no effect in 1.2.0.
- Settings file: strength and thickness. The other four went with the old method.
1.2.0
- New row "Contact Shadows" in the advanced graphics settings: Off,
  Performance or Quality. It applies at once.
- New settings file KCDFarContactShadows.ini: length, strength, thickness,
  foliage, softness, edge fade.
- About half the GPU cost for the same shadows.
- Shadows get a little lighter toward their far end, and fade out at the edges
  of the screen instead of popping.
- Off again at the Low shadow setting, as in the original game.
- No longer replaces Engine\shadercache.pak: a small plugin does the job and
  does not depend on one exact build of the game.
- The installers find GOG, Epic and Xbox app copies, and ask if they don't.
- Removing or disabling the mod no longer leaves the game without sun shadows.
1.0.2
- Tents, awnings, laundry and other hanging cloth: no more dark wedges and
  lines on the cloth where the sun shines through it (for example inside a
  tent), and no dark line where a tent wall meets the floor. The sunlit side
  keeps its contact shadows.
1.0.1
- Fixed a dark square around the sun when facing a low sun (sunrise,
  sunset), mostly at low resolutions such as the Steam Deck's, and dark
  bands on flat ground with a low sun from the side.
1.0
- First release.
