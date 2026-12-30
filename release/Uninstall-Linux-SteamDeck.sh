#!/usr/bin/env bash
# Far Contact Shadows 2.1.3 - uninstaller for Steam Deck / Linux (Proton).
#   bash FarContactShadows-Uninstall.sh [game folder]
# Works from the game folder (the installer leaves a copy there as FarContactShadows-Uninstall.sh),
# from Mods/FarContactShadows, or from the extracted archive anywhere else (it then finds the game
# the same way the installer does).
# What it does:
#   1. If a 1.0 - 1.0.2 shader cache is still in place: puts the original Engine/shadercache.pak back.
#   2. Deletes KCDFarContactShadows.asi and its log next to KingdomCome.exe.
#   3. If no other .asi plugin is left there: deletes version.dll (only the one this mod installs) and
#      takes the Proton prefix line and the Steam launch option out again.
#   4. Deletes the mod folder and its line in Mods/mod_order.txt
#      (skipped for a Vortex-installed copy: remove that one in Vortex).
#   5. Deletes FarContactShadows-Uninstall.sh from the game folder.
set -u

if [ ! -t 1 ] && [ -z "${FCS_TERM:-}" ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  command -v konsole >/dev/null && FCS_TERM=1 exec konsole --hold -e bash "$0" "$@"
  command -v xterm >/dev/null && FCS_TERM=1 exec xterm -hold -e bash "$0" "$@"
fi

die() { echo; echo "ERROR: $*"; exit 1; }
@COMMON_SH@

SELF=$(cd "$(dirname "$0")" && pwd -P)
echo "Far Contact Shadows 2.1.3 - uninstall"
# the copy in the game folder is for that folder only: without KingdomCome.exe there it must not go on to another copy of the game
[ $# = 0 ] && [ "$(basename "$0")" = FarContactShadows-Uninstall.sh ] && set -- "$SELF"
pick_game "$@"
pgrep -f '[K]ingdomCome\.exe' >/dev/null && die "The game is running. Close it first."

# 1. Shader cache of 1.0 - 1.0.2 (first: without the mod, that cache means no sun shadows)
cur=$( [ -f "$E/shadercache.pak" ] && sha "$E/shadercache.pak" )
orig=$( [ -f "$E/shadercache.pak.original" ] && sha "$E/shadercache.pak.original" )
if [ -z "$cur" ] || [ "$cur" = "$TRIM" ]; then
  [ "$orig" = "$STOCK" ] || die "Engine/shadercache.pak is missing or is the one from an older version of this mod, and the backup
shadercache.pak.original is not there. Get the original back first: Steam, right-click the game > Properties > Installed Files >
Verify integrity of game files (Heroic: Verify and Repair). Then run this again."
  mv -f "$E/shadercache.pak.original" "$E/shadercache.pak" || die "Could not restore Engine/shadercache.pak."
  echo "Shader cache: original restored."
elif [ "$cur" = "$STOCK" ] && [ "$orig" = "$STOCK" ]; then
  rm -f "$E/shadercache.pak.original" && echo "Shader cache: already the original. Removed the spare backup Engine/shadercache.pak.original."
fi

# 2. The plugin and its loader
rm -f "$B/KCDFarContactShadows.asi" "$B/KCDFarContactShadows.log" "$B/KCDFarContactShadows.ini"
[ ! -e "$B/KCDFarContactShadows.asi" ] || die "Could not delete $BN/KCDFarContactShadows.asi. Is the game folder write-protected?"
echo "Plugin: $BN/KCDFarContactShadows.asi removed."
LOADER_GONE=0
if [ ! -e "$B/version.dll" ]; then
  echo "Loader: no version.dll there."; LOADER_GONE=1
elif [ "$(sha "$B/version.dll")" != "$UAL_SHA" ]; then
  echo "Loader: $BN/version.dll is not the file this mod installs. Left alone."
elif other_asi; then
  echo "Loader: another .asi plugin is still in $BN. version.dll left in place for it."
else
  rm -f "$B/version.dll" "$B/Ultimate-ASI-Loader-LICENSE.txt"
  [ ! -e "$B/version.dll" ] || die "Could not delete $BN/version.dll. Is the game folder write-protected?"
  echo "Loader: $BN/version.dll removed."; LOADER_GONE=1
fi

# 3. The mod folder
MO=$(find -L "$MODS" -maxdepth 1 -iname mod_order.txt 2>/dev/null | head -n 1)
for pak in "$MODS"/*/Data/FarContactShadows.pak; do
  [ -f "$pak" ] || continue
  D=$(dirname "$(dirname "$pak")"); N=$(basename "$D")
  if grep -qsi 'FarContactShadows\.pak' "$MODS"/vortex.deployment*.json; then
    echo "Mods/$N was installed by Vortex: remove the mod in Vortex now."
    continue
  fi
  # only the files of this mod: there may be other mods or files of the player in the same folder
  rm -f -- "$pak"; [ ! -e "$pak" ] || die "Could not delete Mods/$N. Is the game folder write-protected?"
  if [ ! -e "$D/mod.manifest" ] || grep -qi 'Far Contact Shadows' "$D/mod.manifest"; then
    for f in mod.manifest README.txt Install-Windows.bat Uninstall-Windows.bat Install-Linux-SteamDeck.sh Uninstall-Linux-SteamDeck.sh install/version.dll install/Ultimate-ASI-Loader-LICENSE.txt; do rm -f -- "$D/$f"; done
  fi
  for f in KCDFarContactShadows.asi Bend-Studio-SSS-LICENSE.txt shadercache_fcs.pak; do rm -f -- "$D/install/$f"; done   # the last one: from 1.0.1 and 1.0.2
  rmdir "$D/Data" "$D/install" 2>/dev/null
  if [ -L "$D" ] && [ -z "$(ls -A "$D")" ]; then rm -f -- "$D"; fi   # a link to an empty folder
  if [ -e "$D" ] && ! rmdir "$D" 2>/dev/null; then echo "This mod's files in Mods/$N are deleted. The folder stays: there are other files in it."; continue; fi
  echo "Deleted Mods/$N."
  if [ -n "$MO" ]; then
    if [ -r "$MO" ] && (set -o pipefail; tr -d '\r' < "$MO" | awk -v n="$N" 'tolower($0) != tolower(n) && $0 != "" { printf "%s\r\n", $0 }' > "$MO.fcs-tmp"); then
      mv -f "$MO.fcs-tmp" "$MO" && echo "mod_order.txt: removed $N."
    else
      rm -f "$MO.fcs-tmp"; echo "mod_order.txt: could not be read. Remove the line $N yourself."
    fi
  fi
done

# 4. Proton prefix line and launch option
if [ $LOADER_GONE = 1 ] && is_steam_game && other_steam_copy; then
  echo "Steam: not changed, another Steam copy of the game still needs the setting."; LOADER_GONE=0
elif [ $LOADER_GONE = 1 ] && is_steam_game && [ -n "$(lost_steam_copy)" ]; then
  echo "Steam: not changed. Steam also has the game in $(lost_steam_copy | head -n 1), a drive that is not connected now,"
  echo "and a copy there may still need the setting. Left there it does nothing without the loader."; LOADER_GONE=0
fi
if [ $LOADER_GONE = 1 ] && is_steam_game; then
  prefix_remove
  mapfile -t cfgs < <(user_configs)
  if [ ${#cfgs[@]} -gt 0 ] && command -v python3 >/dev/null && { lo_py check "${cfgs[@]}"; [ $? = 3 ]; }; then
    echo "Steam launch option: not set, nothing to remove."
  elif [ ${#cfgs[@]} -gt 0 ]; then
    if ! command -v python3 >/dev/null || ! wait_steam_closed; then
      echo "Steam launch option: not changed. Remove WINEDLLOVERRIDES=\"version=n,b\" from the game's launch options"
      echo "yourself (Properties > General > Launch Options). Left in place it does nothing without the loader."
    else
      echo "Steam launch option:"
      lo_py remove "${cfgs[@]}"
    fi
  fi
fi

rm -f "$GAME/FarContactShadows-Uninstall.sh"
echo
echo "Done. The game is back to its original shadows."
