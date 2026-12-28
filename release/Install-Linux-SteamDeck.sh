#!/usr/bin/env bash
# Far Contact Shadows 2.1 - installer for Steam Deck / Linux (Proton).
#   bash Install-Linux-SteamDeck.sh [game folder]
# Run it from the extracted archive, wherever that is (Downloads, Mods/FarContactShadows, ...).
# It finds the game itself: in the folder around it (Mods/<mod>), else in every Steam library
# (native and Flatpak Steam, SD cards and other drives Steam knows about), else in Heroic (GOG, Epic)
# and ~/Games. A game folder given as the first argument wins over all of that.
# What it does (nothing else):
#   1. Checks the game is closed.
#   2. Copies the mod to Mods/FarContactShadows (unless it is already there, e.g. from Vortex).
#   3. Adds the mod to Mods/mod_order.txt if that file exists and does not list it yet.
#   4. Copies install/KCDFarContactShadows.asi (the plugin) and install/version.dll (Ultimate ASI Loader)
#      next to KingdomCome.exe. A different version.dll that is already there is left alone.
#   5. Updating from 1.0, 1.0.1 or 1.0.2: puts the original Engine/shadercache.pak back
#      (those versions replaced it, this one does not).
#   6. Steam: adds the line "version"="native,builtin" to the game's Proton prefix (DLL overrides in
#      user.reg, backup kept), so Proton loads version.dll from the game folder, and puts
#      WINEDLLOVERRIDES="version=n,b" in front of the game's launch options (the same setting, kept
#      even if the prefix is reset). Steam has to be closed for the launch option: it rewrites its
#      settings file when it exits. If Steam is running, the installer asks you to close it, or tells
#      you what to type in yourself. Backup kept.
#   7. Copies the uninstaller to the game folder as FarContactShadows-Uninstall.sh.
set -u

# Started by double-click (no terminal): reopen in a terminal so the messages stay readable.
if [ ! -t 1 ] && [ -z "${FCS_TERM:-}" ] && { [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ]; }; then
  command -v konsole >/dev/null && FCS_TERM=1 exec konsole --hold -e bash "$0" "$@"
  command -v xterm >/dev/null && FCS_TERM=1 exec xterm -hold -e bash "$0" "$@"
fi

ASI_SHA=@ASI_SHA@   # install/KCDFarContactShadows.asi
die() { echo; echo "ERROR: $*"; echo "Nothing more was changed."; exit 1; }
@COMMON_SH@

SELF=$(cd "$(dirname "$0")" && pwd -P)
echo "Far Contact Shadows 2.1 - install"
pick_game "$@"
[ "$SELF" != "$GAME" ] || die "Extract the archive into a folder of its own (for example Downloads), not into the game folder itself."
pgrep -f '[K]ingdomCome\.exe' >/dev/null && die "The game is running. Close it first."
for f in Data/FarContactShadows.pak install/KCDFarContactShadows.asi install/version.dll; do [ -f "$SELF/$f" ] || die "$f is missing from $SELF."; done
[ "$(sha "$SELF/install/KCDFarContactShadows.asi")" = "$ASI_SHA" ] || die "install/KCDFarContactShadows.asi is damaged. Download the mod again."
[ "$(sha "$SELF/install/version.dll")" = "$UAL_SHA" ] || die "install/version.dll is damaged. Download the mod again."

# 1. Mod files
INMODS=; COPIES=
[ -d "$MODS" ] && [ "$(cd "$SELF/.." && pwd -P)" = "$(cd "$MODS" && pwd -P)" ] && INMODS=1
for p in "$MODS"/*/Data/FarContactShadows.pak; do
  [ -f "$p" ] || continue; p=$(dirname "$(dirname "$p")")
  [ -n "$INMODS" ] && [ "$(cd "$p" && pwd -P)" = "$(cd "$SELF" && pwd -P)" ] || COPIES="$COPIES${COPIES:+, }Mods/$(basename "$p")"
done
case "$INMODS:$COPIES" in
  1:?*) die "There is another copy of this mod: $COPIES. Delete it (or remove it in Vortex), then run this again.";;
  :*,*) die "There is more than one copy of this mod: $COPIES. Delete all but one, then run this again.";;
esac
if [ -d "$MODS" ] && [ "$(cd "$SELF/.." && pwd -P)" = "$(cd "$MODS" && pwd -P)" ]; then
  MODDIR=$SELF; echo "Mod files: already in Mods/$(basename "$MODDIR")."
else
  MODDIR=
  for p in "$MODS"/*/Data/FarContactShadows.pak; do [ -f "$p" ] && { MODDIR=$(dirname "$(dirname "$p")"); break; }; done
  if [ -n "$MODDIR" ] && grep -qsi 'FarContactShadows\.pak' "$MODS"/vortex.deployment*.json; then
    echo "Mod files: Mods/$(basename "$MODDIR") (installed by Vortex)."
  else
    [ -n "$MODDIR" ] || MODDIR=$MODS/FarContactShadows
    mkdir -p "$MODDIR/Data" && cp -f "$SELF/mod.manifest" "$SELF/README.txt" "$MODDIR/" &&
      cp -f "$SELF/Data/FarContactShadows.pak" "$MODDIR/Data/" || die "Could not copy the mod to $MODDIR."
    echo "Mod files: copied to Mods/$(basename "$MODDIR")."
  fi
fi
NAME=$(basename "$MODDIR")

# 2. mod_order.txt (when it exists, the game loads only the mods listed in it)
MO=$(find "$MODS" -maxdepth 1 -iname mod_order.txt 2>/dev/null | head -n 1)
if [ -z "$MO" ]; then
  echo "mod_order.txt: not present, nothing to add."
elif tr -d '\r' < "$MO" | grep -qixF -- "$NAME"; then
  echo "mod_order.txt: already lists $NAME."
else
  if [ -s "$MO" ] && [ "$(tail -c 1 "$MO" | od -An -tx1 | tr -d ' ')" != "0a" ]; then printf '\r\n' >> "$MO"; fi
  printf '%s\r\n' "$NAME" >> "$MO" || die "Could not add $NAME to Mods/mod_order.txt."
  echo "mod_order.txt: added $NAME."
fi

# 3. The plugin and its loader
cp -f "$SELF/install/KCDFarContactShadows.asi" "$B/" || die "Could not copy the plugin to $B."
rm -f "$B/KCDFarContactShadows.log"
echo "Plugin: $BN/KCDFarContactShadows.asi copied."
if [ -e "$B/version.dll" ] && [ "$(sha "$B/version.dll")" != "$UAL_SHA" ]; then
  echo "Loader: $BN/version.dll is already there and is a different file. Left alone."
  echo "        If it is an ASI loader, the mod loads through it. Check $BN/KCDFarContactShadows.log after a start."
else
  cp -f "$SELF/install/version.dll" "$B/version.dll" || die "Could not copy version.dll to $B."
  cp -f "$SELF/install/Ultimate-ASI-Loader-LICENSE.txt" "$B/" 2>/dev/null
  echo "Loader: $BN/version.dll copied (Ultimate ASI Loader)."
fi

# 4. Update from 1.0 - 1.0.2: the original shader cache goes back
if [ -f "$E/shadercache.pak.original" ] && { [ ! -e "$E/shadercache.pak" ] || [ "$(sha "$E/shadercache.pak")" = "$TRIM" ]; }; then
  if [ "$(sha "$E/shadercache.pak.original")" = "$STOCK" ]; then
    mv -f "$E/shadercache.pak.original" "$E/shadercache.pak" || die "Could not put Engine/shadercache.pak.original back as shadercache.pak."
    echo "Shader cache: the original Engine/shadercache.pak is back (older versions of this mod replaced it)."
  else
    echo "Shader cache: Engine/shadercache.pak.original is not the original file. Left alone; the mod works with the current one."
  fi
elif [ -f "$E/shadercache.pak" ] && [ "$(stat -Lc %s "$E/shadercache.pak")" = 226262161 ] && [ "$(sha "$E/shadercache.pak")" = "$TRIM" ]; then
  echo "Shader cache: still the one from an older version of this mod, and its backup is gone. The mod works with it."
  echo "        Before you remove the mod, get the original back: Steam, Verify integrity of game files."
fi

# 5. Proton: let it load version.dll from the game folder (Wine prefers its own copy otherwise)
PFX=0; LO=0
if is_steam_game; then
  PFXSEEN=0
  while IFS= read -r r; do
    [ -n "$r" ] || continue
    PFXSEEN=1; wait_prefix "$(dirname "$r")"
    if LC_ALL=C grep -qxF "$LINE" "$r"; then
      echo "Proton prefix: override already set."; PFX=1; continue
    fi
    if LC_ALL=C awk '/^\[Software\\\\Wine\\\\DllOverrides\]/ {f=1; next} f && /^$/ {f=0} f && /^"\*?version"=/ {found=1} END {exit !found}' "$r"; then
      echo "Proton prefix: a different setting for version.dll is already there. Left alone: $r"; continue
    fi
    LC_ALL=C grep -q '^\[Software\\\\Wine\\\\DllOverrides\]' "$r" || { echo "Proton prefix: no DLL override list in $r. Left alone."; continue; }
    cp -p "$r" "$r.fcs-backup" || die "Could not back up $r."
    LC_ALL=C awk -v line="$LINE" '
      /^\[Software\\\\Wine\\\\DllOverrides\]/ {f=1}
      f && /^$/ {print line; f=0}
      {print}
      END {if (f) print line}' "$r.fcs-backup" > "$r.fcs-tmp" && mv -f "$r.fcs-tmp" "$r" ||
      die "Could not edit $r (backup: $r.fcs-backup)."
    echo "Proton prefix: override added (backup: user.reg.fcs-backup)."; PFX=1
  done < <(prefixes)
  [ $PFXSEEN = 1 ] || echo "Proton prefix: none found for this game yet (it appears after the first start)."

  mapfile -t cfgs < <(user_configs)
  if [ ${#cfgs[@]} -eq 0 ]; then
    echo "Steam launch option: no Steam user settings found."
  elif ! command -v python3 >/dev/null; then
    echo "Steam launch option: python3 is missing, so it can't be added automatically."
  elif lo_py check "${cfgs[@]}"; then
    echo "Steam launch option: already set."; LO=1
  elif wait_steam_closed; then
    echo "Steam launch option:"
    lo_py add "${cfgs[@]}" && LO=1
  fi
fi
if [ $LO = 0 ]; then
  SUG=
  is_steam_game && [ ${#cfgs[@]} -gt 0 ] && command -v python3 >/dev/null && SUG=$(lo_py suggest "${cfgs[0]}" 2>/dev/null)
  [ -n "$SUG" ] || SUG='WINEDLLOVERRIDES="version=n,b" %command%'
  echo
  if [ $PFX = 1 ]; then
    echo "Steam launch option: not added. The mod still loads through the Proton prefix setting."
    echo "To add the launch option as well (it survives a reset of the prefix), close Steam and run this"
    echo "again, or add it yourself:"
  elif is_steam_game; then
    echo "IMPORTANT: the mod will not load yet. Close Steam and run this again, or add the launch option yourself:"
  else
    echo "IMPORTANT: one step left, the mod does not load without it."
  fi
  is_steam_game && echo "  Steam: right-click Kingdom Come: Deliverance > Properties > General > Launch Options, and set it to:" && echo "    $SUG"
  echo "  Heroic/Lutris: in the game's settings add the environment variable WINEDLLOVERRIDES with the value version=n,b"
fi

cp -f "$SELF/Uninstall-Linux-SteamDeck.sh" "$GAME/FarContactShadows-Uninstall.sh" &&
  echo "Uninstaller copied to the game folder: FarContactShadows-Uninstall.sh"
echo
echo "Done. Start the game; the first start builds the new shadow shader once."
echo "To check: $BN/KCDFarContactShadows.log then says \"stock shader refused\". No such file = the loader did not start (README.txt)."
