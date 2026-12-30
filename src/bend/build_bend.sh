#!/bin/bash
# Compile Bend's shaders with the game's own Microsoft compiler and write them as C arrays (bend_dxbc.h)
set -eu; cd "$(dirname "$0")"; export WINEDEBUG=-all
# usage: FXC=fxc_lite.exe ./build_bend.sh /path/to/KingdomComeDeliverance [WORK_DIR]     (fxc_lite: tools/compat/fxc_lite.c; needs wine)
FXC=$(realpath "${FXC:?fxc_lite.exe, built from tools/compat/fxc_lite.c}"); DLL='Z:'$(realpath "$1/Bin/Win64Shared/d3dcompiler_47.dll" | tr / '\\'); O=${2:-$(mktemp -d)}; mkdir -p $O
inc() { python3 - "$1" "$2" <<'P'
import re,sys
def f(n): return re.sub(r'^#include "([^"]+)"', lambda m: f(m.group(1)), open(n).read(), flags=re.M)
open(sys.argv[2],'w').write(f(sys.argv[1]))
P
}
one() { inc $1.hlsl $O/$2.hlsl; (cd $O; set -- "$1" "$2" "$3" "$4" "${5:-}"; rm -f $2.dxbc; FXC_OUT=$2.dxbc timeout 300 wine "$FXC" "$DLL" $2.hlsl $3 $4 8000 $5 > $2.log 2>&1) || { echo "$2 FAILED"; grep -iE 'error|warning' $O/$2.log | head -${MAXERR:-8} | cut -c1-240; return 1; }; echo "$2 $(tail -1 $O/$2.log | cut -c1-120)"; }
rm -f $O/{setup,b60,b124,mixvs,mixps}.dxbc; pids=()
one bend_setup setup main cs_5_0 & pids+=($!); one bend_main b60 main cs_5_0 SAMPLE_COUNT=60 & pids+=($!); one bend_main b124 main cs_5_0 SAMPLE_COUNT=124 & pids+=($!); one bend_mix mixvs vs vs_5_0 & pids+=($!); one bend_mix mixps ps ps_5_0 & pids+=($!)
for p in ${pids[@]}; do wait $p || { echo "not all shaders compiled: bend_dxbc.h left as it was"; exit 1; }; done
python3 - $O <<'P'
import sys,os
o=sys.argv[1]; t='/* made by build_bend.sh */\n'
for n in ('setup','b60','b124','mixvs','mixps'):
    d=open(f'{o}/{n}.dxbc','rb').read(); assert d[:4]==b'DXBC'; print(n,len(d))
    t+=f'static const BYTE DX_{n}[{len(d)}] = {{'+','.join(str(x) for x in d)+'};\n'
open('bend_dxbc.h','w').write(t)
P
