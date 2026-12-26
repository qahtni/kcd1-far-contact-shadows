// The mod's own cloth rules, copied from ShadowMaskGen.cfx (test build t4)
#define LIGHTINGMODEL_TRANSMITTANCE 1
#define TWO_BITS_EXTRACTION_FACTOR (3.0f + 255.0f / 256.0f)
int FcsLightingModel(float4 bufferA)
{
	return (int)floor(bufferA.w * TWO_BITS_EXTRACTION_FACTOR);
}

bool FcsKey(float4 v, float4 k)
{
	const float4 d = abs(v - k);
	return max(max(d.x, d.y), max(d.z, d.w)) <= 1;
}

// Stored bytes of a key under a seam decal (Cb and specular byte blended toward 127 and 48).
bool FcsKeyDecal(float4 v, float4 k)
{
	if ((abs(v.x - k.x) > 1) || (abs(v.z - k.z) > 0.5) || (v.y < k.y + 1) || (v.y > 128))
		return false;
	const float2 vD = float2(127.0 - k.y, 48.0 - k.w);
	const float2 vP = float2(v.y - k.y, v.w - k.w);
	const float t = saturate(dot(vP, vD) / dot(vD, vD));
	return length(vP - t * vD) <= 1.5;
}

// FarContactShadows nocloth: world cloth (tents, flags, curtains) by its translucency preset; no plant uses these.
float FcsClothClass(float4 bufferA, float4 bufferB, float4 bufferC)
{
	if ((FcsLightingModel(bufferA) != LIGHTINGMODEL_TRANSMITTANCE) || ((bufferB.w * TWO_BITS_EXTRACTION_FACTOR) >= 1.0))
		return 0;
	// Stored bytes: luma (with the lighting model in the top bits), Cb, Cr.
	const float3 vB = floor(float3(bufferA.w, bufferC.z, bufferC.w) * 255.0 + 0.5);
	const bool bGrey = (abs(vB.y - 127) <= 1) && (abs(vB.z - 127) <= 1);
	if (bGrey && (((vB.x >= 77) && (vB.x <= 86)) || ((vB.x >= 90) && (vB.x <= 92))))
		return 1;
	// Orange preset (0.991, 0.584, 0.262): castle curtains and the Vranik canopy.
	const bool bOrange1 = (abs(vB.x - 80) <= 1) && (abs(vB.y - 120) <= 1) && (abs(vB.z - 132) <= 1);
	const bool bOrange2 = (abs(vB.x - 89) <= 1) && (abs(vB.y - 117) <= 1) && (abs(vB.z - 136) <= 1);
	if (bOrange1 || bOrange2)
		return 2;
	// Cloth on presets plants also use: value plus the specular byte (bufferC.y, sqrt of the material Specular).
	const float4 vK = float4(vB, floor(bufferC.y * 255.0 + 0.5));
	if (FcsKey(vK, float4(126, 113, 129, 24)) || FcsKey(vK, float4(126, 113, 129, 25)) || FcsKey(vK, float4(126, 113, 129, 46))
		|| FcsKey(vK, float4(121, 114, 129, 48)) || FcsKey(vK, float4(64, 127, 127, 46)) || FcsKey(vK, float4(95, 120, 128, 25))
		|| FcsKey(vK, float4(98, 119, 128, 41)) || FcsKey(vK, float4(66, 127, 127, 41)) || FcsKey(vK, float4(107, 127, 127, 50))
		|| FcsKey(vK, float4(109, 117, 129, 30)))
		return 3;
	// Same cloth under its seam decals (floor hem, seams).
	if (FcsKeyDecal(vK, float4(126, 113, 129, 24)) || FcsKeyDecal(vK, float4(126, 113, 129, 25)) || FcsKeyDecal(vK, float4(126, 113, 129, 46))
		|| FcsKeyDecal(vK, float4(121, 114, 129, 48)) || FcsKeyDecal(vK, float4(95, 120, 128, 25)) || FcsKeyDecal(vK, float4(98, 119, 128, 41))
		|| FcsKeyDecal(vK, float4(109, 117, 129, 30)))
		return 4;
	return 0;
}

bool FcsIsCloth(float4 bufferA, float4 bufferB, float4 bufferC)
{
	return FcsClothClass(bufferA, bufferB, bufferC) > 0;
}

