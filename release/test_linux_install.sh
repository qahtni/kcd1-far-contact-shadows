#!/usr/bin/env bash
# Tests for Install-/Uninstall-Linux-SteamDeck.sh against fake game folders (no real game or Steam is
# touched: HOME points into a temp folder, pgrep is a stand-in).
#   bash release/test_linux_install.sh BUILT_FOLDER      (BUILD/release/FarContactShadows, made by build_release.sh)
set -u
PKG=$(cd "$1" && pwd -P); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; PASS=0; FAIL=0
check() { if eval "$2"; then PASS=$((PASS + 1)); echo "  ok   $1"; else FAIL=$((FAIL + 1)); echo "  FAIL $1"; tail -n 25 "$T/out" | sed 's/^/       | /'; fi; }
mkdir -p "$T/bin"; printf '#!/bin/bash\n[ "$1" = -f ] && [ -e "$FAKE/game" ] && echo 4343 && exit 0\n[ "$2" = steam ] && [ -e "$FAKE/steam" ] && echo 4242 && exit 0\nexit 1\n' > "$T/bin/pgrep"; chmod 755 "$T/bin/pgrep"
REGTXT='WINE REGISTRY Version 2\n\n[Software\\\\Wine\\\\DllOverrides] 1793000000\n#time=1dc4e0000000000\n"atl100"="native,builtin"\n\n[Software\\\\Wine\\\\Drivers] 1793000000\n"Audio"="pulse"\n'
VDF='"UserLocalConfigStore"\n{\n\t"Software"\n\t{\n\t\t"Valve"\n\t\t{\n\t\t\t"Steam"\n\t\t\t{\n\t\t\t\t"apps"\n\t\t\t\t{\n\t\t\t\t\t"379430"\n\t\t\t\t\t{\n\t\t\t\t\t\t"LaunchOptions"\t\t"-devmode"\n\t\t\t\t\t}\n\t\t\t\t}\n\t\t\t}\n\t\t}\n\t}\n}\n'
home() { rm -rf "$T/h" "$T/fake"; H=$T/h; mkdir -p "$H" "$T/fake"; }
game() { mkdir -p "$1/$2" "$1/Engine" "$1/Data"; echo x > "$1/$2/KingdomCome.exe"; echo cache > "$1/Engine/shadercache.pak"; }
steam() { ST=$H/.local/share/Steam; G=$ST/steamapps/common/KingdomComeDeliverance; REG=$ST/steamapps/compatdata/379430/pfx/user.reg; LC=$ST/userdata/111/config/localconfig.vdf
  game "$G" Bin/Win64; mkdir -p "$(dirname "$REG")" "$(dirname "$LC")"; printf "$REGTXT" > "$REG"; printf "$VDF" > "$LC"; cp "$REG" "$T/reg0"; cp "$LC" "$T/lc0"; }
run() { env -u DISPLAY -u WAYLAND_DISPLAY HOME="$H" PATH="$T/bin:$PATH" FAKE="$T/fake" FCS_TERM=1 bash "$@" < /dev/null > "$T/out" 2>&1; RC=$?; }
I=$PKG/Install-Linux-SteamDeck.sh
has() { [ -f "$1/KCDFarContactShadows.asi" ] && cmp -s "$1/version.dll" "$PKG/install/version.dll"; }

echo "Steam:"; home; steam; run "$I"
check "installs" '[ $RC = 0 ] && has "$G/Bin/Win64" && [ -f "$G/Mods/FarContactShadows/Data/FarContactShadows.pak" ] && [ -f "$G/FarContactShadows-Uninstall.sh" ]'
check "shader cache untouched" '[ "$(cat "$G/Engine/shadercache.pak")" = cache ] && [ ! -e "$G/Engine/shadercache.pak.original" ]'
check "prefix line and launch option" 'grep -qx "\"version\"=\"native,builtin\"" "$REG" && grep -q "WINEDLLOVERRIDES=.*version=n,b.*-devmode" "$LC"'
run "$I"; check "second run changes nothing more" '[ $RC = 0 ] && [ $(grep -c "\"version\"=" "$REG") = 1 ] && [ $(grep -o version=n,b "$LC" | wc -l) = 1 ]'
run "$G/FarContactShadows-Uninstall.sh"
check "uninstall removes everything" '[ $RC = 0 ] && [ ! -e "$G/Bin/Win64/version.dll" ] && [ ! -e "$G/Bin/Win64/KCDFarContactShadows.asi" ] && [ ! -e "$G/Mods/FarContactShadows" ] && [ ! -e "$G/FarContactShadows-Uninstall.sh" ]'
check "prefix and launch options as before" 'cmp -s "$REG" "$T/reg0" && cmp -s "$LC" "$T/lc0"'
home; steam; touch "$T/fake/steam"; run "$I"; check "Steam running: installs, says how to set the option" '[ $RC = 0 ] && has "$G/Bin/Win64" && cmp -s "$LC" "$T/lc0" && grep -q "Launch Options, and set it to" "$T/out"'
home; steam; touch "$T/fake/game"; run "$I"; check "game running: refuses" '[ $RC = 1 ] && [ ! -e "$G/Mods" ]'
home; steam; echo other > "$G/Bin/Win64/version.dll"; run "$I"; check "foreign version.dll kept" '[ $RC = 0 ] && [ "$(cat "$G/Bin/Win64/version.dll")" = other ]'
home; steam; mkdir -p "$G/Mods"; printf 'A\r\nB' > "$G/Mods/mod_order.txt"; echo x > "$G/Bin/Win64/KCDPerf.asi"; run "$I"
check "mod_order.txt gets the line" '[ "$(tr -d "\r" < "$G/Mods/mod_order.txt" | tr "\n" ,)" = "A,B,FarContactShadows," ]'
run "$G/FarContactShadows-Uninstall.sh"; check "uninstall leaves the loader for another plugin" '[ $RC = 0 ] && [ -e "$G/Bin/Win64/version.dll" ] && grep -q "version=n,b" "$LC" && [ "$(tr -d "\r" < "$G/Mods/mod_order.txt" | tr "\n" ,)" = "A,B," ]'

echo "Other stores:"
home; steam; mkdir -p "$G/Mods"; printf 'FarContactShadows\nB\nA' > "$G/Mods/mod_order.txt"; run "$I"; check "mod_order.txt with Linux line ends: listed once" '[ $(grep -c FarContact "$G/Mods/mod_order.txt") = 1 ]'
run "$G/FarContactShadows-Uninstall.sh"; echo C >> "$G/Mods/mod_order.txt"; check "  after the uninstall another line can follow" '[ "$(tr -d "\r" < "$G/Mods/mod_order.txt" | tr "\n" ,)" = "B,A,C," ]'
home; steam; mkdir -p "$G/Mods/Old one/Data"; echo old > "$G/Mods/Old one/Data/FarContactShadows.pak"; cp -r "$PKG" "$G/Mods/FCS new"; run "$G/Mods/FCS new/Install-Linux-SteamDeck.sh"
check "unpacked in Mods next to an older copy: refuses and names it" '[ $RC = 1 ] && grep -q "Mods/Old one" "$T/out" && [ ! -e "$G/Bin/Win64/KCDFarContactShadows.asi" ]'
rm -r "$G/Mods/Old one"; run "$G/Mods/FCS new/Install-Linux-SteamDeck.sh"; check "  without the older copy: installs" '[ $RC = 0 ] && has "$G/Bin/Win64"'
home; steam; mkdir -p "$ST/userdata/222/config"; printf '"UserLocalConfigStore"\n{\n}\n' > "$ST/userdata/222/config/localconfig.vdf"; run "$I"; check "second Steam account without settings: the first one is enough" '[ $RC = 0 ] && grep -q version=n,b "$LC" && ! grep -qi "not added" "$T/out"'
home; G="$H/Games/Heroic/Kingdom Come Deliverance"; game "$G" bin/Win64; run "$I"; check "GOG in ~/Games, lower-case bin" '[ $RC = 0 ] && has "$G/bin/Win64" && [ ! -e "$G/Bin" ] && grep -q "WINEDLLOVERRIDES with the value" "$T/out"'
run "$G/FarContactShadows-Uninstall.sh"; check "  and uninstall" '[ $RC = 0 ] && [ ! -e "$G/bin/Win64/version.dll" ]'
home; G="$T/two"; rm -rf "$G"; game "$G" bin/Win64MasterMasterEpicPGO; mkdir -p "$G/bin/Win64"; cp "$G/bin/Win64MasterMasterEpicPGO/KingdomCome.exe" "$G/bin/Win64/"
run "$I" "$G"; check "Epic with a copy named Win64: the real folder" '[ $RC = 0 ] && has "$G/bin/Win64MasterMasterEpicPGO" && [ ! -e "$G/bin/Win64/KCDFarContactShadows.asi" ]'
home; G="$T/bak"; rm -rf "$G"; game "$G" Bin/Win64; cp -r "$G/Bin/Win64" "$G/Bin/Win64 - Copy"; cp -r "$G/Bin/Win64" "$G/Bin/A backup"
run "$I" "$G"; check "Win64 with backups next to it" '[ $RC = 0 ] && has "$G/Bin/Win64" && [ ! -e "$G/Bin/Win64 - Copy/KCDFarContactShadows.asi" ]'
home; G="$T/unk"; rm -rf "$G"; game "$G" Bin/SomethingNew; run "$I" "$G"; check "unknown folder name" '[ $RC = 0 ] && has "$G/Bin/SomethingNew"'
home; G="$T/drive2/KCD"; rm -rf "$G"; game "$G" Bin/Win64MasterMasterEpicPGO; mkdir -p "$H/.config/heroic/legendaryConfig/legendary"; printf '{"Eel": {"install_path": "%s", "x": 1}}' "$G" > "$H/.config/heroic/legendaryConfig/legendary/installed.json"
run "$I"; check "Epic in Heroic on another drive" '[ $RC = 0 ] && has "$G/Bin/Win64MasterMasterEpicPGO"'
rm -rf "$G/Mods"; home; run "$I" "$G/Bin"; check "folder argument: the Bin folder works too" '[ $RC = 0 ] && [ -d "$G/Mods/FarContactShadows" ]'
home; run "$I"; check "no game: says so" '[ $RC = 1 ] && grep -q "not found" "$T/out"'

if [ -n "${KCD_ENGINE:-}" ]; then   # KCD_ENGINE = Engine folder of a real 1.9.8 game, TRIMMED = shadercache_fcs.pak of 1.0 - 1.0.2
  echo "Update from 1.0.2:"
  home; steam; ln -s "$KCD_ENGINE/shadercache.pak" "$G/Engine/shadercache.pak.original"; rm "$G/Engine/shadercache.pak"; ln -s "$TRIMMED" "$G/Engine/shadercache.pak"
  run "$I"; check "original cache back" '[ $RC = 0 ] && [ "$(readlink "$G/Engine/shadercache.pak")" = "$KCD_ENGINE/shadercache.pak" ] && [ ! -e "$G/Engine/shadercache.pak.original" ]'
  home; steam; rm "$G/Engine/shadercache.pak"; ln -s "$TRIMMED" "$G/Engine/shadercache.pak"; run "$I"
  check "backup gone: installs and warns" '[ $RC = 0 ] && has "$G/Bin/Win64" && grep -q "Verify integrity" "$T/out"'
  run "$G/FarContactShadows-Uninstall.sh"; check "  uninstall refuses instead of removing the shadows" '[ $RC = 1 ] && [ -e "$G/Mods/FarContactShadows" ]'
fi
echo "$PASS passed, $FAIL failed"; [ $FAIL = 0 ]
