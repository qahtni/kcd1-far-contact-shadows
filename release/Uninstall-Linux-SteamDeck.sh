#!/usr/bin/env bash
# Far Contact Shadows 1.2.0 - uninstaller for Steam Deck / Linux (Proton).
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
echo "Far Contact Shadows 1.2.0 - uninstall"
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
rm -f "$B/KCDFarContactShadows.asi" "$B/KCDFarContactShadows.log" "$B/KCDFarContactShadows.ini" && echo "Plugin: $BN/KCDFarContactShadows.asi removed."
LOADER_GONE=0
if [ ! -e "$B/version.dll" ]; then
  echo "Loader: no version.dll there."; LOADER_GONE=1
elif [ "$(sha "$B/version.dll")" != "$UAL_SHA" ]; then
  echo "Loader: $BN/version.dll is not the file this mod installs. Left alone."
elif [ -n "$(find "$B" "$B/scripts" "$B/plugins" -maxdepth 1 -iname '*.asi' 2>/dev/null | head -n 1)" ]; then
  echo "Loader: another .asi plugin is still in $BN. version.dll left in place for it."
else
  rm -f "$B/version.dll" "$B/Ultimate-ASI-Loader-LICENSE.txt" && echo "Loader: $BN/version.dll removed."; LOADER_GONE=1
fi

# 3. The mod folder
MO=$(find "$MODS" -maxdepth 1 -iname mod_order.txt 2>/dev/null | head -n 1)
for pak in "$MODS"/*/Data/FarContactShadows.pak; do
  [ -f "$pak" ] || continue
  D=$(dirname "$(dirname "$pak")"); N=$(basename "$D")
  if grep -qsi 'FarContactShadows\.pak' "$MODS"/vortex.deployment*.json; then
    echo "Mods/$N was installed by Vortex: remove the mod in Vortex now."
    continue
  fi
  if [ -n "$MO" ]; then
    tr -d '\r' < "$MO" | awk -v n="$N" 'tolower($0) != tolower(n) && $0 != "" { printf "%s%s", (c++ ? "\r\n" : ""), $0 }' > "$MO.fcs-tmp" &&
      mv -f "$MO.fcs-tmp" "$MO" && echo "mod_order.txt: removed $N."
  fi
  rm -rf -- "$D" && echo "Deleted Mods/$N."
done

# 4. Proton prefix line and launch option
if [ $LOADER_GONE = 1 ] && is_steam_game; then
  while IFS= read -r r; do
    [ -n "$r" ] || continue
    LC_ALL=C grep -qxF "$LINE" "$r" || continue
    wait_prefix "$(dirname "$r")"
    cp -p "$r" "$r.fcs-backup" || die "Could not back up $r."
    LC_ALL=C awk -v line="$LINE" '
      /^\[Software\\\\Wine\\\\DllOverrides\]/ {f=1}
      f && /^$/ {f=0}
      f && $0 == line {next}
      {print}' "$r.fcs-backup" > "$r.fcs-tmp" && mv -f "$r.fcs-tmp" "$r" || die "Could not edit $r (backup: $r.fcs-backup)."
    echo "Proton prefix: override removed (backup: user.reg.fcs-backup)."
  done < <(prefixes)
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
