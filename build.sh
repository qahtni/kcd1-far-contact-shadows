#!/usr/bin/env bash
# Builds Far Contact Shadows from your own copy of Kingdom Come: Deliverance (made for 1.9.8).
# The repo holds no game files: the stock shader and shader cache are read from the game's paks.
# Needs python3, 7z (p7zip), mingw-w64, wine, fxc_lite.exe (built from tools/compat/fxc_lite.c) and two files of Ultimate ASI Loader v10.0.2 (MIT): dinput8.dll from
# Ultimate-ASI-Loader-NoPDB_x64.zip and LICENSE (https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/tag/v10.0.2).
# usage: FXC=fxc_lite.exe UAL_DLL=dinput8.dll UAL_LICENSE=LICENSE ./build.sh /path/to/KingdomComeDeliverance [BUILD_DIR]   (default: ./build)
set -euo pipefail
VERSION=2.1.3
GAME=${1:?usage: ./build.sh /path/to/KingdomComeDeliverance [BUILD_DIR]}
HERE=$(cd "$(dirname "$0")" && pwd)
B=${2:-$HERE/build}
mkdir -p "$B"; B=$(cd "$B" && pwd -P)
[ "$B" != "$(cd "$HERE" && pwd -P)" ] || { echo "BUILD_DIR must not be the repository itself: its release folder would be deleted"; exit 1; }
grep -q "<version>$VERSION</version>" "$HERE/src/mod.manifest" || { echo "src/mod.manifest has another version than $VERSION"; exit 1; }

# 1. Stock shader sources from Engine/shaders.pak (ShadowCommon.cfi is only needed by tools/compat).
python3 -I - "$GAME/Engine/shaders.pak" "$B/stock" <<'EOF'
import sys, zipfile, os
pak, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
with zipfile.ZipFile(pak) as z:
    for name in ('Shaders/HWScripts/CryFX/ShadowMaskGen.cfx', 'Shaders/HWScripts/CryFX/ShadowCommon.cfi'):
        open(os.path.join(out, os.path.basename(name)), 'wb').write(z.read(name))
EOF

# 2. The mod shader: far contact shadows (make_sss_mod.py), then the Proton-compatible helpers and the
#    low-sun fix and the tent/cloth fixes (make_compat.py). The settings are those of release 1.0.2.
python3 -I "$HERE/src/make_sss_mod.py" "$B/stock/ShadowMaskGen.cfx" "$B/base" "" \
    len=0.06 steps=24 thick=0.04 foliage=1 thin=1 folsplit=0.75:0.8,0.5:1 > /dev/null
python3 -I "$HERE/src/make_compat.py" "$B/base/src/ShadowMaskGen.cfx" "$B/compat" version=$VERSION \
    ownsurface=1 nocloth=1 speckeys=1 decalkeys=1 clothblock=1 > /dev/null
#    then the live settings, skipped pixels, edge fade and soft ends of 1.2.0 (make_live.py).
python3 -I "$HERE/src/make_live.py" "$B/compat/src/ShadowMaskGen.cfx" "$HERE/src/mod.manifest" "$B/live"
#    then the fixed thickness setting and the pass past the last cascade (make_far.py).
python3 -I "$HERE/src/make_far.py" "$B/live/src/ShadowMaskGen.cfx" "$B/mod"
cp "$B/live/FarContactShadows/mod.manifest" "$B/mod/FarContactShadows/"

# 3. The plugin: makes the game compile the mod's shader instead of using its stock one, and draws the contact shadows (src/bend,
#    compiled shaders included; src/bend/build_bend.sh makes them again). The shaders for torches and other local lights hold the game's
#    own code, so they are made here from your copy of the game (about a minute).
python3 "$HERE/src/lights/build_lights.py" "$GAME" "${FXC:?fxc_lite.exe, built from tools/compat/fxc_lite.c}" "$B/lights"
GI=0 "$HERE/src/build_plugin.sh" > /dev/null

# 4. The release archive.
"$HERE/release/build_release.sh" "$B" "$VERSION" "${UAL_DLL:?dinput8.dll of Ultimate ASI Loader v10.0.2}" "${UAL_LICENSE:?its LICENSE file}"

# Compare with the 2.1.3 build (game 1.9.8, Steam build 22623230).
check() {
    local got; got=$(sha256sum "$2" | cut -d' ' -f1)
    if [ "$got" = "$3" ]; then echo "  $1: matches release $VERSION"; else echo "  $1: differs from release $VERSION ($got)"; fi
}
echo "Checks:"
check "stock ShadowMaskGen.cfx" "$B/stock/ShadowMaskGen.cfx" 101111eccec487cc854ccf42b1e03095d6c957f023d7b60d18b7778a7c034c5b
check "Data/FarContactShadows.pak" "$B/mod/FarContactShadows/Data/FarContactShadows.pak" 8c687b78c8383464dc44d1bf71137359df630a267eb31f9c26c760f709e93806
echo "A different stock file means a different game version: check the mod before using it there."
