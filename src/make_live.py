#!/usr/bin/env python3
"""Live settings, skipped pixels, screen-edge fade and softer ends for the mod's shader (1.2.0). Runs after make_compat.py.

usage: make_live.py MOD_ShadowMaskGen.cfx MANIFEST OUT_DIR [slota=7] [slotb=8] [dev=1]

The plugin writes two constant vectors the sun shadow pass does not use (PB_TempData[slota], [slotb]) before every pass:
  vFcsLiveA = (7312, mode, length factor, strength)      mode 0 Off (the game's own contact shadows), 1 Performance, 2 Quality
  vFcsLiveB = (thickness factor, foliage strength factor, soft end 0..1, edge fade as a part of the screen height)
Without the plugin's mark 7312 the shader uses mode Quality and the defaults below, so it can never read rubbish as settings.
dev=1 adds mode 3 = Quality without the skipping, to measure what the skipping saves.
Writes OUT_DIR/src/ShadowMaskGen.cfx (CRLF) and OUT_DIR/FarContactShadows/{mod.manifest,Data/FarContactShadows.pak}.
"""
import os, sys, zipfile
src, manifest, out = sys.argv[1:4]
opts = dict(a.split('=', 1) for a in sys.argv[4:])
unknown = {a.split('=', 1)[0] for a in sys.argv[4:]} - set('dev slota slotb'.split())
assert not unknown, ('unknown options', unknown)
sa, sb, dev = opts.get('slota', '7'), opts.get('slotb', '8'), opts.get('dev') == '1'
s = open(src, 'rb').read().decode('ascii').replace('\r\n', '\n')

def rep(old, new):
    global s
    assert s.count(old) == 1, ('expected once', old[:90], s.count(old))
    s = s.replace(old, new, 1)

rep('float4 BlendInfo 							: PB_TempData[15];\n', f'''float4 BlendInfo 							: PB_TempData[15];

// FarContactShadows live settings: written by KCDFarContactShadows.asi into two constants this pass does not use.
// A = (7312 = valid, mode, length factor, strength), B = (thickness factor, foliage strength factor, soft end, edge fade)
float4 vFcsLiveA						: PB_TempData[{sa}];
float4 vFcsLiveB						: PB_TempData[{sb}];
''')

# the ray function: settings as parameters
rep('inout float fInShadow, const bool bFcsRecvFol, const int2 vFcsPix0, const bool bFcsCloth)\n{\n',
    'inout float fInShadow, const bool bFcsRecvFol, const int2 vFcsPix0, const bool bFcsCloth, const int nFcsMode, const float4 vFcsSetA, const float4 vFcsSetB)\n{\n')
rep('	const float fFcsLenScale = 0.06;\n', '	const float fFcsLenScale = 0.06 * vFcsSetA.z;\n')
rep('	const int nFcsSteps = 24;\n', '	const int nFcsSteps = (nFcsMode == 1) ? 12 : 24;\n')
rep('	const float fFcsThickRel = 0.04;\n', '	const float fFcsThickRel = 0.04 * vFcsSetB.x;\n')
rep('	const float fFcsFadeStart = 1000;\n	const float fFcsFadeEnd = 1200;\n',
    '''	// Performance ends at 100 m instead.
	const float fFcsFadeStart = (nFcsMode == 1) ? 75 : 1000;
	const float fFcsFadeEnd = (nFcsMode == 1) ? 100 : 1200;
''')
rep('''		const float fFcsFolStrength = (bFcsRecvFol ? 1 : 0.8);
''', '''		const float fFcsFolStrength = (bFcsRecvFol ? 1 : 0.8) * vFcsSetB.y;
''')
rep('''		if (bFcsFol)
			fFcsOcc *= fFcsFolStrength;
''', '''		if (bFcsFol)
			fFcsOcc *= fFcsFolStrength;
		// The end of the ray fades out, so a shadow gets lighter away from its blocker instead of stopping at a hard line.
		const float fFcsT = (s + 1.0) / nFcsSteps;
		fFcsOcc *= 1 - vFcsSetB.z * fFcsT * fFcsT;
		// Blockers near the screen edge fade out, so shadows do not pop when their blocker leaves the picture.
		const float2 vFcsEdge = min(vTC.xy, 1 - vTC.xy) * float2(PS_ScreenSize.x / PS_ScreenSize.y, 1);
		fFcsOcc *= saturate(min(vFcsEdge.x, vFcsEdge.y) / max(vFcsSetB.w, 1e-4));
''')
rep('	float fInSSS = 1 - fFcsOccMax * fFcsClothKeep;\n', '	float fInSSS = 1 - fFcsOccMax * fFcsClothKeep * vFcsSetA.w;\n')

# same result with less work: read the G-buffer only where the depth test hits, stop once no later step can add shadow
rep('''		int2 vFcsPix = int2(vTC.xy * PS_ScreenSize.xy);
''', '''		vTC0 += vFcsStep;
		[branch] if ((fRayDepth <= fScrDepth) || (fRayDepth >= fScrDepth + fFcsThick))
			continue;
		int2 vFcsPix = int2(vTC.xy * PS_ScreenSize.xy);
''')
rep('''		fFcsOccMax = max(fFcsOccMax, fFcsOcc);

		vTC0 += vFcsStep;
	}
''', '''		fFcsOccMax = max(fFcsOccMax, fFcsOcc);
		if (fFcsOccMax >= 1 - vFcsSetB.z * fFcsT * fFcsT)
			break;
	}
''')

# the game's own contact shadows for mode Off
rep('///////////////// shadows pixel shader //////////////////\n', '''// Mode Off: the stock CalculateDetailSSShadow (ShadowCommon.cfi) in floats, for Proton's shader compiler. Same maths.
void FcsStockSSShadow(const float fDepth0, const float3 vPosWS, const float3 vDirLight, const float4x4 matComposite, inout float fInShadow)
{
	float4 vTC0 = mul(matComposite, float4(vPosWS, 1));
	float4 vTC1 = mul(matComposite, float4(vPosWS + normalize(vDirLight), 1));
	float4 vTCD = (vTC1 - vTC0) * 0.0015;
	float fInSSS = 1;
	vTC0 += vTCD;
	[loop] for (int s = 0; s < 16; s++)
	{
		float4 vTC = vTC0 / vTC0.w;
		vTC.xy = vTC.xy * 0.5f + 0.5f;
		vTC.y = 1 - vTC.y;
		if (vTC.x < 0 || vTC.x > 1 || vTC.y < 0 || vTC.y > 1)
			break;
		float fScrDepth = FcsSceneDepth(vTC.xy) * PS_NearFarClipDist.y;
		float fRayDepth = (g_PS_ProjRatio.y / (vTC.z - g_PS_ProjRatio.x)) * PS_NearFarClipDist.y - 0.01;
		float fSurDens = 1 - 200 * max(fScrDepth - fRayDepth, max(fRayDepth - fScrDepth - 0.03, 0) / 3);
		fInSSS = min(fInSSS, 1 - fSurDens);
		vTC0 += vTCD;
		vTCD *= 1.05;
	}
	fInSSS = lerp(fInSSS, 1, saturate(fDepth0 * PS_NearFarClipDist.y - 2.0));
	fInShadow = min(fInSSS, fInShadow);
}

///////////////// shadows pixel shader //////////////////
''')

rep('''	// FarContactShadows nocloth: is this world cloth (tents, flags, curtains)?
	const bool bFcsCloth = FcsIsCloth(sceneGBufferA[pixelCoord], sceneGBufferB[pixelCoord], sceneGBufferC[pixelCoord]);
''', '')
# the pixel shader: weight of this cascade first, then only the pixels that need the ray
a = s.index("	// FarContactShadows foliage=1: no translucency exclusion")
b = s.index('#if %_RT_SAMPLE2\n	int lightingModel = lightingModelSSS;')
nomode3 = '(nFcsMode != 3) && ' if dev else ''
s = s[:a] + f'''	// FarContactShadows: settings from the plugin, or the defaults if it is not there
	const bool bFcsLive = (abs(vFcsLiveA.x - 7312) < 0.25);
	const float4 vFcsSetA = bFcsLive ? vFcsLiveA : float4(0, 2, 1, 1);
	const float4 vFcsSetB = bFcsLive ? vFcsLiveB : float4(1, 1, 0, 0);
	const int nFcsMode = (int)(vFcsSetA.y + 0.5);

	// How much this cascade counts here (its edge fade and the blends between cascades; stock does this at the end)
	float fFcsWeight = saturate(fFadeF);
	if (BlendTexGen[3][3] != 0)// blend inwards
	{{
		float4 pBlendVP = CalcHomogeneousBlendPos(SceneDepth, IN.WPos.xy);
		fFcsWeight *= BlendVP(pBlendVP.xyz, false);
	}}

	float3 WorldP = g_vViewPos.xyz + IN.WS_ViewVect * SceneDepth;
	// FarContactShadows folsplit: is the shadow falling on foliage (translucent, no skin profile)?
	const bool bFcsRecvFol = (lightingModelSSS == LIGHTINGMODEL_TRANSMITTANCE) && ((sceneGBufferB[pixelCoord].w * TWO_BITS_EXTRACTION_FACTOR) < 1.0);
	if (nFcsMode > 0)
	{{
		// Nothing to see: already in shadow, outside this cascade, or an opaque surface turned away from the sun (it gets no sun light)
		const bool bFcsAway = (lightingModelSSS != LIGHTINGMODEL_TRANSMITTANCE) && (dot(normalize(sceneGBufferA[pixelCoord].xyz * 2 - 1), g_PS_SunLightDir.xyz) < -0.01);
		const bool bFcsSkip = {nomode3}((fInShadow < 0.002) || (fFcsWeight < 0.002) || bFcsAway || ((nFcsMode == 1) && (SceneDepth * PS_NearFarClipDist.y > 100)));
		[branch] if (!bFcsSkip)
		{{
			// Is this world cloth (tents, flags, curtains)?
			const bool bFcsCloth = FcsIsCloth(sceneGBufferA[pixelCoord], sceneGBufferB[pixelCoord], sceneGBufferC[pixelCoord]);
			// Sun screen-space shadows in every cascade, also on grass, leaves and tents (stock: cascade 0 only, no foliage)
			CalculateFarSSShadow( SceneDepth, WorldP, WorldP + g_PS_SunLightDir.xyz, CompMatrix, fInShadow, bFcsRecvFol, int2(pixelCoord), bFcsCloth, nFcsMode, vFcsSetA, vFcsSetB );
		}}
	}}
	else
	{{
#if %_RT_SAMPLE2
		[branch] if (!bFcsRecvFol)
			FcsStockSSShadow( SceneDepth, WorldP, g_PS_SunLightDir.xyz, CompMatrix, fInShadow );
#endif
	}}

''' + s[b:]
a = s.index('	OUT.Color *= saturate(fFadeF);\n', s.index('DeferredShadowPS(')); b = s.index('#if %_RT_SAMPLE3 // Outward Blend', a)
s = s[:a] + '	OUT.Color *= fFcsWeight;\n\n' + s[b:]

crlf = s.replace('\n', '\r\n').encode('ascii')
os.makedirs(os.path.join(out, 'src'), exist_ok=True)
open(os.path.join(out, 'src', 'ShadowMaskGen.cfx'), 'wb').write(crlf)
mod = os.path.join(out, 'FarContactShadows'); os.makedirs(os.path.join(mod, 'Data'), exist_ok=True)
open(os.path.join(mod, 'mod.manifest'), 'wb').write(open(manifest, 'rb').read())
info = zipfile.ZipInfo('Shaders/HWScripts/CryFX/ShadowMaskGen.cfx', (2026, 1, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED
with zipfile.ZipFile(os.path.join(mod, 'Data', 'FarContactShadows.pak'), 'w') as z: z.writestr(info, crlf)
print(out, len(crlf), 'bytes')
