FAR CONTACT SHADOWS 1.2.0
Expanded Screen Space Shadows
Kingdom Come: Deliverance (1.9.8)
Author: mrtaxerman

The game's sun screen-space shadows (contact shadows) only run in the
nearest sun shadow cascade and fade out after about 3 m. This mod runs them
in every sun shadow cascade, so they reach as far as the sun shadows do
(about 250 m at the highest shadow setting), and lets grass and foliage
receive them. Shadows cast by foliage use separate thickness and strength
on foliage and on other surfaces.

FILES IN THIS ARCHIVE
- mod.manifest, Data\FarContactShadows.pak: the mod (modified ShadowMaskGen
  shader).
- install\KCDFarContactShadows.asi: the plugin. It keeps the game from using
  its two precompiled sun shadow shaders, so the game builds the modded one.
- install\version.dll: Ultimate ASI Loader 10.0.2 by ThirteenAG (MIT
  license, included). It loads the plugin.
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

UPDATING FROM 1.0, 1.0.1 OR 1.0.2
Run the new installer. It also puts the original Engine\shadercache.pak back,
which those versions replaced.

INSTALL BY HAND (NO SCRIPT)
To open the game folder: in Steam, right-click Kingdom Come: Deliverance >
Manage > Browse local files. It holds Bin, Data, Engine and Mods.
1. In the game folder, create Mods\FarContactShadows (create Mods first if
   it is not there) and copy mod.manifest and the Data folder into it.
2. Copy install\KCDFarContactShadows.asi and install\version.dll next to
   KingdomCome.exe: Bin\Win64, on Epic Bin\Win64MasterMasterEpicPGO.
3. If Mods\mod_order.txt exists, add FarContactShadows on a new line.
4. Linux: set the launch option WINEDLLOVERRIDES="version=n,b" %command%

SETTINGS
In the game: Settings > Advanced Graphics Settings > Contact Shadows (below
Shadows): Off, Performance or Quality. It applies at once.
- Off: the game's own contact shadows (about 3 m).
- Performance: up to 100 m, about half the cost of Quality.
- Quality: as far as the sun shadows reach.
More in KCDFarContactShadows.ini next to KingdomCome.exe (made at the first
start): length, strength, thickness, foliage, softness and edge fade. You can
edit it while the game runs. Delete it to get the defaults back.

DOES IT WORK?
The first start after installing builds the new shadow shader once. Then open
KCDFarContactShadows.log next to KingdomCome.exe:
- "stock shader refused": the mod is active.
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

GOOD TO KNOW
- No game files are replaced, so "Verify integrity" does not turn it off.
- Does not work together with other mods that replace ShadowMaskGen.cfx.
- At the Low shadow setting the game turns contact shadows off, also with this
  mod.
- Reach depends on the shadow quality setting.

CHANGES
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
