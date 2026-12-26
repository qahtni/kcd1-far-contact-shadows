#!/usr/bin/env python3
"""make_far.py RELEASE_1.2.0.cfx OUT_DIR: the 2.0 shader. Thickness moves out of slot 8 x (the game stores the cascade's edge fade there), and the pass gets a kind:
0 cascade, 1 far pass (contact shadows where the last cascade ends), 2 far pass showing its weight, 3 far pass showing sqrt(depth / 4000 m), 4 cascade that draws nothing."""
import sys, os, zipfile
src, out = sys.argv[1:3]
s = open(src, newline='').read().replace('\r\n', '\n')
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, (s.count(a), a[:80]); s = s.replace(a, b)
rep('// A = (7312 = valid, mode, length factor, strength), B = (thickness factor, foliage strength factor, soft end, edge fade)',
    '// A = (7312 + mode + 16 * kind, length factor, strength, thickness factor), B = (the game\'s own: edge fade of this cascade, foliage strength factor, soft end, edge fade)\n'
    '// kind: 0 = a cascade, 1 = the plugin\'s far pass: contact shadows where the last cascade ends')
rep('0.06 * vFcsSetA.z', '0.06 * vFcsSetA.y'); rep('0.04 * vFcsSetB.x', '0.04 * vFcsSetA.w'); rep('fFcsClothKeep * vFcsSetA.w', 'fFcsClothKeep * vFcsSetA.z')
rep('(nFcsMode == 1) ? 75 : 1000', '(nFcsMode == 1) ? 75 : 2500'); rep('(nFcsMode == 1) ? 100 : 1200', '(nFcsMode == 1) ? 100 : 4000')
rep('''	const bool bFcsLive = (abs(vFcsLiveA.x - 7312) < 0.25);
	const float4 vFcsSetA = bFcsLive ? vFcsLiveA : float4(0, 2, 1, 1);
	const float4 vFcsSetB = bFcsLive ? vFcsLiveB : float4(1, 1, 0, 0);
	const int nFcsMode = (int)(vFcsSetA.y + 0.5);
''', '''	const float fFcsCode = vFcsLiveA.x - 7312;
	const bool bFcsLive = (fFcsCode > -0.25) && (fFcsCode < 8192);
	const float4 vFcsSetA = bFcsLive ? vFcsLiveA : float4(0, 1, 1, 1);
	const float4 vFcsSetB = bFcsLive ? vFcsLiveB : float4(0, 1, 0, 0);
	// test build: code = mode + 16 * kind + 128 * near preset + 1024 * step rule
	const float fFcsCodeI = bFcsLive ? floor(fFcsCode + 0.5) : 2;
	const float fFcsStepRule = floor(fFcsCodeI / 1024);
	const float fFcsNear = floor((fFcsCodeI - 1024 * fFcsStepRule) / 128);
	const float fFcsRest = fFcsCodeI - 1024 * fFcsStepRule - 128 * fFcsNear;
	const float fFcsKind = floor(fFcsRest / 16);
	const int nFcsMode = (int)(fFcsRest - 16 * fFcsKind + 0.5);
	const bool bFcsFar = (fFcsKind > 0.5) && (fFcsKind < 3.5);
''')
rep('''	float3 WorldP = g_vViewPos.xyz + IN.WS_ViewVect * SceneDepth;
	// FarContactShadows folsplit''', '''	// Far pass: what the last cascade leaves over at its edge, and everything outside it. There is no shadow map: lit, but for the contact shadows. No sky
	if (bFcsFar)
	{
		const bool bFcsInside = (max(fDist.x, fDist.y) < 1) && (P0.z > 0) && (P0.z < 1);
		fFcsWeight = 1 - (bFcsInside ? saturate(1 - pow(max(fDist.x, fDist.y), 8)) : 0);
		if ((fFcsWeight < 0.01) || (SceneDepth > 0.9999))
			fFcsWeight = 0;
		fInShadow = 1;
	}

	float3 WorldP = g_vViewPos.xyz + IN.WS_ViewVect * SceneDepth;
	// FarContactShadows folsplit''')
rep('	OUT.Color *= fFcsWeight;\n', '''	if (bFcsFar)
		OUT.Color = 1 - fInShadow;
	OUT.Color *= fFcsWeight;
	if (fFcsKind > 1.5)
		OUT.Color = (fFcsKind > 3.5) ? 0 : (fFcsKind > 2.5) ? sqrt(saturate(SceneDepth * PS_NearFarClipDist.y / 4000)) : fFcsWeight;
''')
# close objects and the step rule
rep('const bool bFcsCloth, const int nFcsMode, const float4 vFcsSetA, const float4 vFcsSetB)', 'const bool bFcsCloth, const int nFcsMode, const float4 vFcsSetA, const float4 vFcsSetB, const float fFcsNear, const float fFcsStepRule)')
rep('bFcsCloth, nFcsMode, vFcsSetA, vFcsSetB );', 'bFcsCloth, nFcsMode, vFcsSetA, vFcsSetB, fFcsNear, fFcsStepRule );')
# near preset: never shorter / thinner than the values at 2.5, 5, 10 m
rep('	const float fFcsLenMin = 0.034;', '	const float fFcsLenMin = (fFcsNear > 2.5) ? 0.6 : (fFcsNear > 1.5) ? 0.3 : (fFcsNear > 0.5) ? 0.15 : 0.034;')
rep('	const float fFcsThickMin = 0.03;', '	const float fFcsThickMin = (fFcsNear > 2.5) ? 0.4 : (fFcsNear > 1.5) ? 0.2 : (fFcsNear > 0.5) ? 0.1 : 0.03;')
rep('	const int nFcsSteps = (nFcsMode == 1) ? 12 : 24;\n', '	int nFcsSteps = (nFcsMode == 1) ? 12 : 24;\n')
rep('	float4 vFcsStep = (vTC1 - vTC0) * (fFcsScaleSS / nFcsSteps);\n', """	[branch] if (fFcsStepRule > 0.5)
	{
		// steps by the ray's length on screen: rule 1 = 4 pixels apart, 12 - 48; 2 = 4 pixels, 12 - 96; 3 = 2 pixels, 12 - 384 (reference); 4 = 6 pixels, 6 - 32; 5 = 4 pixels, 6 - 64
		const float4 vFcsEndC = vTC0 + (vTC1 - vTC0) * fFcsScaleSS;
		const float2 vFcsLenPix = (vFcsEndC.xy / max(vFcsEndC.w, 0.05) - vTC0.xy / vTC0.w) * 0.5 * PS_ScreenSize.xy;
		const float fFcsApart = (fFcsStepRule > 4.5) ? 4 : (fFcsStepRule > 3.5) ? 6 : (fFcsStepRule > 2.5) ? 2 : 4;
		const float fFcsFew = (fFcsStepRule > 3.5) ? 6 : 12;
		const float fFcsMany = (fFcsStepRule > 4.5) ? 64 : (fFcsStepRule > 3.5) ? 32 : (fFcsStepRule > 2.5) ? 384 : (fFcsStepRule > 1.5) ? 96 : 48;
		nFcsSteps = (int)clamp(ceil(max(abs(vFcsLenPix.x), abs(vFcsLenPix.y)) / fFcsApart), fFcsFew, fFcsMany);
	}
	float4 vFcsStep = (vTC1 - vTC0) * (fFcsScaleSS / nFcsSteps);
""")
rep('		float4 vTC = vTC0 / vTC0.w;\n		vTC.xy = vTC.xy * 0.5f + 0.5f;\n		vTC.y = 1 - vTC.y;\n\n', '		if (vTC0.w < 0.02)\n			break;\n		float4 vTC = vTC0 / vTC0.w;\n		vTC.xy = vTC.xy * 0.5f + 0.5f;\n		vTC.y = 1 - vTC.y;\n\n')
# far pass: no shadow map filter (its result is not used), and nothing at all where its weight is 0
rep('  float fInShadow = FcsCalcShadow(P0, NoiseP, bContactHardening);\n', """  // the far pass has no shadow map: the branch is on a constant, so its cost is saved for the whole pass
  float fInShadow = 1;
  [branch] if ((vFcsLiveA.x < 7312 + 15.5) || (frac((vFcsLiveA.x - 7312 + 0.5) / 128) * 8 < 1) || (vFcsLiveA.x > 7312 + 8192))
    fInShadow = FcsCalcShadow(P0, NoiseP, bContactHardening);
""")
# far pass: pixels with nothing to do leave at once (no blending); rules 6 and 7 = 12 and 16 fixed steps
rep("""		if ((fFcsWeight < 0.01) || (SceneDepth > 0.9999))
			fFcsWeight = 0;
""", """		if ((fFcsWeight < 0.01) || (SceneDepth > 0.9999))
			fFcsWeight = 0;
		if ((fFcsWeight == 0) && (fFcsKind < 1.5))
			discard;
""")
rep('	[branch] if (fFcsStepRule > 0.5)\n', '	if (fFcsStepRule > 5.5)\n		nFcsSteps = (fFcsStepRule > 6.5) ? 16 : 12;\n	[branch] if ((fFcsStepRule > 0.5) && (fFcsStepRule < 5.5))\n')
rep('const bool bFcsSkip = (', 'const bool bFcsSkip = ((vFcsSetA.z <= 0) || ')   # strength 0 (also: Bend\'s method is on): no ray at all
b = s.replace('\n', '\r\n').encode('ascii'); os.makedirs(out + '/src', exist_ok=True); os.makedirs(out + '/FarContactShadows/Data', exist_ok=True)
open(out + '/src/ShadowMaskGen.cfx', 'wb').write(b)
info = zipfile.ZipInfo('Shaders/HWScripts/CryFX/ShadowMaskGen.cfx', (2026, 1, 1, 0, 0, 0)); info.compress_type = zipfile.ZIP_DEFLATED
with zipfile.ZipFile(out + '/FarContactShadows/Data/FarContactShadows.pak', 'w') as z: z.writestr(info, b)
print(out, len(b), 'bytes')
