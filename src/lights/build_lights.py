#!/usr/bin/env python3
"""build_lights.py [--gi] GAME_DIR FXC_LITE.exe [WORK_DIR]: makes lights_dxbc.bin and lights_table.h next to this file.

The game computes all torches, candles and other local lights in one compute shader, TiledDeferredShadingCS (DeferredShading.cfx,
TiledShading.cfi). Engine/shadercache.pak holds 28 compiled variants of it. This script reads the source and the compiled variants
from your own copy of the game, adds the short shadow ray of lights.hlsli to the source, and compiles the 25 variants listed in
variants.txt with the game's own Microsoft compiler (through wine). The 3 variants of the "very experimental" full GI mode are left out.
The result holds the game's shader, so it is not in this repository. fxc_lite.exe is built from tools/compat/fxc_lite.c.
Needs python3, cpp (gcc) and wine."""
import os,re,struct,subprocess,sys,tempfile,zipfile
from concurrent.futures import ThreadPoolExecutor
HERE=os.path.dirname(os.path.abspath(__file__))

# ---- the game's files ----
def lzss(s, n):
    ring=bytearray(4096); r=4096-18; o=bytearray(); i=0; fl=0
    while len(o)<n and i<len(s):
        fl>>=1
        if not fl&0x100: fl=s[i]|0xff00; i+=1
        if fl&1: c=s[i:i+1]; i+=1
        else:
            if i+1>=len(s): break
            a=s[i]; b=s[i+1]; i+=2; p=a|(b&0xf0)<<4; c=None
            for k in range((b&15)+3):
                x=ring[(p+k)&4095]; o.append(x); ring[r]=x; r=(r+1)&4095
        if c is not None: o+=c; ring[r]=c[0]; r=(r+1)&4095
    return bytes(o[:n])
def stock_variants(pak):
    """number of the entry -> compiled shader"""
    b=zipfile.ZipFile(pak).read('Shaders/cache/d3d11/cgcshaders/deferredshading@tileddeferredshadingcs.fxcb'); n,d=struct.unpack_from('<II',b,8); out={}
    for i in range(n):
        crc,sz,of=struct.unpack_from('<III',b,d+12*i); fl=sz>>24; sz&=0xffffff
        if fl&0x20 or of+sz>len(b): continue
        r=lzss(b[of+4:of+sz],struct.unpack_from('<I',b,of)[0]); k=r.find(b'DXBC')
        if k>=0: out[f'{i:02d}']=r[k:k+struct.unpack_from('<I',r,k+24)[0]]
    return out
def sources(pak,d):
    with zipfile.ZipFile(pak) as z:
        for n in z.namelist():
            if n.startswith('Shaders/HWScripts/CryFX/') and not n.endswith('/'): open(os.path.join(d,os.path.basename(n)),'wb').write(z.read(n))

# ---- names and places in a compiled shader ----
def chunks(x):
    n=struct.unpack_from('<I',x,28)[0]
    return {x[o:o+4].decode():x[o+8:o+8+struct.unpack_from('<I',x,o+4)[0]] for o in struct.unpack_from(f'<{n}I',x,32)}
def s(b,o): return b[o:b.index(b'\0',o)].decode()
def rdef(x):
    b=chunks(x)['RDEF']; ncb,ocb,nb,ob,ver,flags,ocr=struct.unpack_from('<7I',b,0); big=b[28:32]==b'RD11'; vs=40 if big else 24
    B=[]; C=[]
    for i in range(nb):
        nm,ty,rt,dim,ns,bp,bc,fl=struct.unpack_from('<8I',b,ob+32*i); B.append((s(b,nm),ty,rt,dim,ns,bp,bc,fl))
    for i in range(ncb):
        nm,nv,ov,sz,fl,ty=struct.unpack_from('<6I',b,ocb+24*i); V=[]
        for j in range(nv):
            f=struct.unpack_from('<6I',b,ov+vs*j); t=struct.unpack_from('<6H',b,f[4]); V.append((s(b,f[0]),f[1],f[2],f[3],t))
        C.append((s(b,nm),sz,ty,V))
    return B,C,s(b,ocr),hex(flags),hex(ver)

# ---- source of one variant: functions from the game's source, declarations from the stock shader's own binding table ----
def flat(d,flags,patch=None):
    low={f.lower():f for f in os.listdir(d)}
    def inc(n,seen=()):
        t=open(f'{d}/{low[n.lower()]}','rb').read().decode('latin1').replace('\r\n','\n')
        if patch and n.lower()=='tiledshading.cfi': t=patch(t)
        return re.sub(r'^[ \t]*#include\s+"([^"]+)".*$',lambda m: inc(m.group(1)),t,flags=re.M)
    t=inc('DeferredShading.cfx'); t=re.sub(r'%(_[A-Za-z0-9_]+)',r'\1',t); t=re.sub(r'^([ \t]*#.*)$',lambda m: re.sub(r'%([A-Z][A-Z0-9_]+)',r'MTL_\1',m.group(1)),t,flags=re.M)
    p=subprocess.run(['cpp','-undef','-P','-nostdinc','-w',*[f'-D{f}=1' for f in flags]],input=t.encode('latin1'),stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    return p.stdout.decode('latin1')
def items(t):
    """top level items: (kind, name, text)"""
    out=[]; i=0; n=len(t)
    while i<n:
        while i<n and t[i] in ' \t\n;': i+=1
        if i>=n: break
        s=i; d=0; a=0
        while i<n:
            c=t[i]
            if c=='"': i=t.index('"',i+1)
            elif c in '{(': d+=1
            elif c in '})':
                d-=1
                if d==0 and c=='}':
                    i+=1; j=i
                    while j<n and t[j] in ' \t\n': j+=1
                    if j<n and t[j]==';': i=j+1
                    break
            elif c==';' and d==0: i+=1; break
            i+=1
        x=t[s:i]; h=x.split('{')[0]
        m=re.match(r'\s*(?:\[[^\]]*\]\s*)*(struct|cbuffer|technique|typedef)\s+(\w+)',x)
        if m: out.append((m.group(1),m.group(2),x)); continue
        m=re.match(r'\s*(?:\[[^\]]*\]\s*)*(?:static |inline |const |precise )*[\w<>, ]+?\s+(\w+)\s*\(',h)
        if m and '{' in x and '=' not in h.split('(')[0]: out.append(('func',m.group(1),x)); continue
        m=re.search(r'(\w+)\s*(?:\[[^\]]*\]\s*)*(?::[^={;<]*)?(?:<[^>]*>)?\s*(?:=.*|\{.*)?;?\s*$',x,re.S)
        for nm in ([m.group(1)] if m and m.group(1) not in KW else []): out.append(('var',nm,x))
    return out
TY={(1,3,1,4):'float4',(2,3,4,4):'row_major float4x4',(3,3,4,4):'column_major float4x4',(1,3,1,3):'float3',(1,3,1,2):'float2',(0,3,1,1):'float'}
KW=set('float4 float3 float2 float half half2 half3 half4 int uint bool register void'.split())
def build(src,stock,flags,patch=None,extra=''):
    B,C,_,_,_=rdef(stock); it=items(flat(src,flags,patch)); by={}
    for k,nm,x in it: by.setdefault(nm,[]).append((k,x))
    have={}; decl=[]; order=[]
    for nm,sz,ty,V in C:
        if ty: continue
        slot=next(b[5] for b in B if b[0]==nm and b[1]==0); decl.append(f'cbuffer {nm} : register(b{slot})\n{{')
        for v,o,s,fl,t in V: decl.append(f"\t{TY[t[:4]]} {v}{'[%d]'%t[4] if t[4] else ''} : packoffset(c{o//16}{'.'+'xyzw'[o%16//4] if o%16 else ''});"); have[v]=1
        decl.append('};')
    regs={b[0]:('s' if b[1]==3 else 'u' if b[1] in(4,6,8) else 't')+str(b[5]) for b in B if b[1]}
    done=set(); out=[]; missing=set()
    def need(nm,frm):
        if nm in done or nm in have: return
        if nm not in by: return
        done.add(nm)
        for k,x in by[nm]:
            if k=='technique': continue
            body=x
            if k=='var':
                y=re.sub(r'\s*<[^<>]*(?:=|;)[^<>]*>','',x); y=re.sub(r':\s*register\(\w+\)','',y); y=re.sub(r':\s*[A-Z]+_\w+(\[\w+\])?','',y); y=y.split('{')[0].split('=')[0] if re.match(r'\s*(sampler|Sampler|Texture)',y) else y
                y=y.strip().rstrip(';').strip(); r=regs.get(nm); body=y+(f' : register({r})' if r else '')+';'
            for w in dict.fromkeys(re.findall(r'[A-Za-z_]\w*',x)):
                if w!=nm: need(w,nm)
            out.append(body)
    need('TiledDeferredShadingCS',None)
    return '\n'.join(decl)+'\n'+extra+'\n'+'\n'.join(out)+'\n'

# ---- our change ----
def patch(t):
    def r(a,b):
        nonlocal t
        assert t.count(a)==1,(t.count(a),a[:60]); t=t.replace(a,b)
    h=open(f'{HERE}/lights.hlsli').read()
    r('[numthreads(TILED_SHADING_TILE_SIZE_X, TILED_SHADING_TILE_SIZE_Y, 1)]\nvoid TiledDeferredShadingCS(',h+'\n[numthreads(TILED_SHADING_TILE_SIZE_X, TILED_SHADING_TILE_SIZE_Y, 1)]\nvoid TiledDeferredShadingCS(')
    r('''					shadowTerm = 1 - dot(light.shadowChannelIndex, shadowOcclusion.rgba);
				}
''','''					shadowTerm = 1 - dot(light.shadowChannelIndex, shadowOcclusion.rgba);
				}
				bool fcsArea = lightType == TILEDLIGHT_TYPE_REGULAR_AREA;
				uint fcsKind = fcsArea ? 4 : light.shadowParams.x > 0 ? 1 : 2;
				[branch] if (lightType != TILEDLIGHT_TYPE_SUN && shadowTerm > 0 && NdotL > 0 && ((uint)FCS_L[GroupID.z + 1].z & fcsKind))
					shadowTerm *= FcsLocalShadow(GroupID.z, pixelCoord, position, surfNormal, fcsArea ? ComputeNearestLightOnRectangle(position, light.posRad.xyz - position, light.projectorMatrix) : light.posRad.xyz - position, linearZ);
''')
    return t

def main():
    gi=sys.argv[1]=='--gi'   # test build: also the 3 variants of the full GI mode (variants_gi.txt), into lights_gi.bin and lights_gi.h
    if gi: del sys.argv[1]
    game,fxc=os.path.abspath(sys.argv[1]),os.path.abspath(sys.argv[2]); work=os.path.abspath(sys.argv[3]) if len(sys.argv)>3 else tempfile.mkdtemp()
    src=f'{work}/src'; os.makedirs(src,exist_ok=True); sources(f'{game}/Engine/shaders.pak',src); stock=stock_variants(f'{game}/Engine/shadercache.pak')
    V=[p for p in map(str.split,open(f'{HERE}/variants.txt')) if p]; base=len(V)   # number in the shader cache, first 8 bytes of the checksum, switches
    if gi: V+=[p for p in map(str.split,open(f'{HERE}/variants_gi.txt')) if p]
    F={p[0]:p[2:] for p in V}
    other=[p[0] for p in V if p[0] not in stock or struct.unpack_from('<Q',stock[p[0]],4)[0]!=int(p[1],16)]   # the switches belong to exactly these shaders
    if other: sys.exit(f'another version of the game: its lighting shaders {" ".join(other)} are not the known ones')
    dll='Z:'+f'{game}/Bin/Win64Shared/d3dcompiler_47.dll'.replace('/','\\')
    def one(k):
        open(f'{work}/{k}.hlsl','w').write(build(src,stock[k],['_CS','_RT_SAMPLE0']+[x if x.startswith('FEATURE') else '_RT_'+x for x in F[k]],patch))
        o=f'{work}/{k}.dxbc'
        if os.path.exists(o): os.remove(o)
        with open(f'{work}/{k}.log','w') as log: subprocess.run(['wine',fxc,dll,f'{k}.hlsl','TiledDeferredShadingCS','cs_5_0','9008'],cwd=work,env={'WINEDEBUG':'-all',**os.environ,'FXC_OUT':f'{k}.dxbc'},stdout=log,stderr=log,timeout=600)
        return os.path.exists(o)
    with ThreadPoolExecutor(int(os.environ.get('JOBS',min(6,os.cpu_count() or 1)))) as ex: bad=[k for k,ok in zip(F,ex.map(one,F)) if not ok]
    if bad: sys.exit(f'not compiled: {" ".join(bad)} (see {work}/NUMBER.log)')
    blob=b''; rows=[]; mark=struct.pack('<4f',7312.0625,1370.125,4711.25,815.5)
    for k in F:
        st=stock[k]; d=open(f'{work}/{k}.dxbc','rb').read(); assert d.count(mark)==1,k
        A,B=rdef(st),rdef(d)   # same textures, buffers and constants as the stock shader, or the game could not use it
        assert [x[:7] for x in A[0]]==[x[:7] for x in B[0]],('bindings differ',k); assert [[v[:3] for v in c[3]] for c in A[1]]==[[v[:3] for v in c[3]] for c in B[1]],('constants differ',k)
        rows.append((struct.unpack_from('<Q',st,4)[0],len(blob),len(d),d.find(mark)-48)); blob+=d+b'\0'*(-len(d)%16)
    out='lights_gi' if gi else 'lights_dxbc'; open(f'{HERE}/{out}.bin','wb').write(blob)
    h='/* made by build_lights.py: the game\'s tiled lighting shaders (first 8 bytes of the checksum), ours in '+out+'.bin, place of the settings table */\n'+(f'#define LIGHTS_GI {base}\n' if gi else '')+'#define LIGHTS_N %d\nstatic const struct { ULONGLONG stock; DWORD at, len, table; } LV[LIGHTS_N] = {\n'%len(rows)+''.join('\t{ 0x%016xull, %d, %d, %d },\n'%r for r in rows)+'};\n'
    open(f'{HERE}/'+('lights_gi.h' if gi else 'lights_table.h'),'w').write(h)
    print(len(rows),'variants,',len(blob),'bytes')
main()
