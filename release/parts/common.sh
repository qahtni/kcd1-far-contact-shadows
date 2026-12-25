UAL_SHA=@UAL_SHA@   # install/version.dll
STOCK=309c3619a2f7eea7ac31ba6df6301f42bf1d42d44b8c261afc4c6ab1b1ec8f55  # original Engine/shadercache.pak of game version 1.9.8
TRIM=09c8201b9b204797f93cfd2d3e477df84fa2bea4effe536b0eb405e412747b03   # the one versions 1.0 - 1.0.2 of this mod installed
LINE='"version"="native,builtin"'
sha() { sha256sum "$1" | cut -d' ' -f1; }
sub() { find "$1" -maxdepth 1 -type d -iname "$2" 2>/dev/null | head -n 1; }   # folder by name, any case (GOG has "bin")
bin_dir() {  # the folder in Bin that holds KingdomCome.exe (its name differs: Win64, on Epic Win64MasterMasterEpicPGO)
  # more than one: the known names win, Epic's first (some have a copy of it named Win64); the others are backups
  local b l; b=$(sub "$1" bin); [ -n "$b" ] || return 1
  l=$(find "$b" -mindepth 2 -maxdepth 2 -type f -iname kingdomcome.exe -printf '%h\n' 2>/dev/null | sort); [ -n "$l" ] || return 1
  { grep -i '/win64mastermasterepicpgo$' <<< "$l"; grep -i '/win64$' <<< "$l"; echo "$l"; } | head -n 1
}
is_game() { [ -n "$(sub "$1" engine)" ] && bin_dir "$1" >/dev/null; }
steam_libs() {  # every Steam library folder, one per line
  local r
  for r in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/root" \
           "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/.var/app/com.valvesoftware.Steam/data/Steam"; do
    [ -d "$r/steamapps" ] || continue
    echo "$r"; sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)"[[:space:]]*$/\1/p' "$r/steamapps/libraryfolders.vdf" 2>/dev/null
  done
}
heroic_dirs() {  # install folders of the GOG and Epic games in Heroic (native and Flatpak)
  local c
  for c in "$HOME/.config/heroic" "$HOME/.var/app/com.heroicgameslauncher.hgl/config/heroic"; do
    cat "$c/gog_store/installed.json" "$c/legendaryConfig/legendary/installed.json" 2>/dev/null |
      grep -oE '"install_path"[[:space:]]*:[[:space:]]*"[^"]+"' | sed 's/^.*:[[:space:]]*"//; s/"$//'
  done
}
find_game() {  # candidate game folders, one per line
  local d lib
  for d in "$SELF/../.." "$SELF"; do is_game "$d" && { (cd "$d" && pwd -P); return; }; done
  steam_libs | while IFS= read -r lib; do d=$lib/steamapps/common/KingdomComeDeliverance; is_game "$d" && (cd "$d" && pwd -P); done
  heroic_dirs | while IFS= read -r d; do is_game "$d" && (cd "$d" && pwd -P); done
  find "$HOME/Games" -maxdepth 7 -type f -ipath '*/bin/*/kingdomcome.exe' -printf '%h\n' 2>/dev/null |
    while IFS= read -r d; do d=$(dirname "$(dirname "$d")"); is_game "$d" && (cd "$d" && pwd -P); done
}
pick_game() {  # sets GAME, B, BN, E, MODS from the first argument or the search
  local found i n d
  if [ $# -ge 1 ]; then
    for d in "$1" "$1/.." "$1/../.."; do is_game "$d" && { GAME=$(cd "$d" && pwd -P); break; }; done
    [ -n "${GAME:-}" ] || die "No Kingdom Come: Deliverance in $1. It is the folder that holds Bin, Data and Engine."
  else
    mapfile -t found < <(find_game | awk '!seen[$0]++')
    if [ ${#found[@]} -eq 0 ]; then
      die "Kingdom Come: Deliverance not found. Run it with the game folder:
  bash $(basename "$0") \"/path/to/KingdomComeDeliverance\""
    elif [ ${#found[@]} -eq 1 ]; then
      GAME=${found[0]}
    else
      echo "Found more than one copy of the game:"; for i in "${!found[@]}"; do echo "  $((i + 1))) ${found[$i]}"; done
      [ -t 0 ] || die "Run it again with the game folder as the first argument."
      read -r -p "Which one? Number: " n
      [[ "$n" =~ ^[0-9]+$ ]] && [ "$n" -ge 1 ] && [ "$n" -le ${#found[@]} ] || die "No such number."
      GAME=${found[$((n - 1))]}
    fi
  fi
  echo "Game folder: $GAME"
  B=$(bin_dir "$GAME"); BN=${B#"$GAME"/}; E=$(sub "$GAME" engine)
  MODS=$(sub "$GAME" mods); [ -n "$MODS" ] || MODS=$GAME/Mods
}
steam_roots() {  # Steam installs (not libraries), each once
  local r
  for r in "$HOME/.local/share/Steam" "$HOME/.steam/steam" "$HOME/.steam/root" \
           "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/.var/app/com.valvesoftware.Steam/data/Steam"; do
    [ -d "$r/userdata" ] && (cd "$r" && pwd -P)
  done | awk '!seen[$0]++'
}
user_configs() {  # every Steam user's localconfig.vdf, newest first: the account in use
  local r f
  steam_roots | while IFS= read -r r; do
    for f in "$r"/userdata/*/config/localconfig.vdf; do
      [ -f "$f" ] && [ "$(basename "$(dirname "$(dirname "$f")")")" != 0 ] && echo "$(stat -c %Y "$f") $f"
    done
  done | sort -rn | cut -d' ' -f2-
}
prefixes() {  # user.reg of the game's Steam Proton prefix(es)
  steam_libs | while IFS= read -r lib; do
    r=$lib/steamapps/compatdata/379430/pfx/user.reg; [ -f "$r" ] && echo "$(cd "$(dirname "$r")" && pwd -P)/user.reg"
  done | awk '!seen[$0]++'
}
is_steam_game() { case "$GAME" in */steamapps/common/*) return 0;; esac; return 1; }
steam_running() { pgrep -x steam >/dev/null; }
lo_py() {  # Steam launch option editor (source: release/parts/launch_option.py)
  python3 -I - "$@" <<'FCS_PY'
@LAUNCH_OPTION_PY@
FCS_PY
}
wait_steam_closed() {  # 0 = Steam is closed now, 1 = the user skipped or nobody can answer
  local a i
  while steam_running; do
    echo "Steam is running. Steam saves its settings when it closes, which would undo this change."
    [ -t 0 ] || return 1
    echo "Close Steam now: Steam menu > Exit (Desktop Mode: right-click the Steam icon in the taskbar > Exit Steam)."
    read -r -p "Press Enter when Steam is closed, or type S and press Enter to skip this step: " a || return 1
    case $a in s|S) return 1;; esac
    for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do steam_running || break; read -r -t 1 _ < /dev/null; done
  done
  return 0
}
prefix_busy() {  # is a wineserver of this prefix still alive? (it rewrites user.reg when it exits)
  local p
  for p in $(pgrep -x wineserver); do
    tr '\0' '\n' < "/proc/$p/environ" 2>/dev/null | grep -qxF "WINEPREFIX=$1" && return 0
  done
  return 1
}
wait_prefix() {
  local i
  for i in 1 2 3 4 5 6 7 8 9 10; do prefix_busy "$1" || return 0; read -r -t 1 _ < /dev/null; done
  prefix_busy "$1" && die "Proton is still running for this game. Wait a few seconds and run this again."
}
