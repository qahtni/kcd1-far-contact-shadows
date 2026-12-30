#!/usr/bin/env bash
# Packs BUILD/FarContactShadows-VERSION.7z in the mod-folder layout (Vortex deploys it as-is into
# Mods/<mod>/; the installers copy it to Mods/FarContactShadows/). Called by ../build.sh.
# Inputs: BUILD/mod/FarContactShadows/{mod.manifest,Data/FarContactShadows.pak} (src/make_compat.py),
# src/out/KCDFarContactShadows.asi (src/build_plugin.sh), release/{README.txt,*.bat,*.sh}, and
#   UAL_DLL     = dinput8.dll of Ultimate ASI Loader v10.0.2 (Ultimate-ASI-Loader-NoPDB_x64.zip), shipped as version.dll
#   UAL_LICENSE = that project's LICENSE file (MIT)
# .bat/README get CRLF; .sh stay LF and executable.
# usage: release/build_release.sh BUILD_DIR VERSION UAL_DLL UAL_LICENSE
set -euo pipefail
B=$(cd "$1" && pwd -P); V=$2; UAL=$(realpath "$3"); LIC=$(realpath "$4")
R=$(cd "$(dirname "$0")" && pwd -P); ASI=$R/../src/out/KCDFarContactShadows.asi
[ "$(sha256sum "$UAL" | cut -d' ' -f1)" = 57ec56390c92a18b82f58855e63c93985e254d1e29d5f75cbc28dc08f96c8a12 ] ||
  { echo "$UAL is not dinput8.dll of Ultimate ASI Loader v10.0.2 (x64)"; exit 1; }
[ "$B" != "$(dirname "$R")" ] || { echo "The build folder must not be the repository itself: its release folder would be deleted. Leave it out for ./build"; exit 1; }
M=$B/mod/FarContactShadows; S=$B/release/FarContactShadows; OUT=$B/FarContactShadows-$V.7z
rm -rf "$S"; mkdir -p "$S/Data" "$S/install"
cp -p "$M/Data/FarContactShadows.pak" "$S/Data/"
cp -p "$M/mod.manifest" "$S/"
cp "$ASI" "$S/install/"; sed 's/\r$//; s/$/\r/' "$R/../src/bend/LICENSE.txt" > "$S/install/Bend-Studio-SSS-LICENSE.txt"; cp "$UAL" "$S/install/version.dll"; sed 's/\r$//; s/$/\r/' "$LIC" > "$S/install/Ultimate-ASI-Loader-LICENSE.txt"
python3 -I - "$R" "$S" "$ASI" "$UAL" <<'PY'
import hashlib, os, re, sys, runpy
R, S, asi, ual = sys.argv[1:]
render = runpy.run_path(os.path.join(R, 'kcd_render.py'))['render']
sha = lambda p: hashlib.sha256(open(p, 'rb').read()).hexdigest()
rd = lambda n: open(os.path.join(R, n), encoding='utf-8').read().replace('\r\n', '\n')
v = {'ASI_SIZE': str(os.path.getsize(asi)), 'UAL_SIZE': str(os.path.getsize(ual)), 'ASI_SHA': sha(asi), 'UAL_SHA': sha(ual),
     'FINDGAME': rd('parts/findgame.bat').rstrip('\n'), 'COMMON_SH': render('fcs', rd('parts/common.sh')).rstrip('\n')}
for n in ('Install-Windows.bat', 'Uninstall-Windows.bat', 'README.txt', 'Install-Linux-SteamDeck.sh', 'Uninstall-Linux-SteamDeck.sh'):
    t = rd(n)
    for _ in range(2):   # COMMON_SH holds a placeholder itself
        t = re.sub('@(' + '|'.join(v) + ')@', lambda m: v[m[1]], t)
    if not n.endswith('.sh'): t = t.replace('\n', '\r\n')
    p = os.path.join(S, n); open(p, 'w', encoding='utf-8', newline='').write(t); os.chmod(p, 0o755 if n.endswith('.sh') else 0o644)
PY
for f in "$S"/*.sh; do bash -n "$f"; done
rm -f "$OUT"; (cd "$S" && 7z a -t7z -mx=9 "$OUT" . >/dev/null)
7z t "$OUT" >/dev/null && echo "built $OUT ($(stat -c %s "$OUT") bytes)"
