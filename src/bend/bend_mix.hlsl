// Puts Bend's result into the game's sun shadow mask (1 = shadow, the darker value wins by the blend state), with the mod's rules for the surface that gets the shadow
#include "bend_common.hlsli"
#include "bend_cloth.hlsli"
Texture2D<float> gBendTex : register(t16);
Texture2D<float> gDepth : register(t17);
Texture2D<float4> gA : register(t18);
Texture2D<float4> gC : register(t19);
Texture2D<float4> gB : register(t20);
ByteAddressBuffer gPar : register(t21);
float4 vs(uint i : SV_VertexID) : SV_Position { return float4(i == 1 ? 3 : -1, i == 2 ? -3 : 1, 0, 1); }
float iz(int2 p) { return 1.0 / max(gDepth[p], 1e-6); }
float4 ps(float4 pos : SV_Position) : SV_Target
{
	const int2 p = int2(pos.xy);
	float s = 1 - gBendTex[p];
	if (gOpt.w > 1) return gBendTex[p];
	if (s <= 0 && gOpt.w == 0) discard;
	[branch] if (s > 0)
	{
		const float d = gDepth[p];
		const float4 a = gA[p];
		const bool trans = FcsLightingModel(a) == LIGHTINGMODEL_TRANSMITTANCE;
		if (!trans && dot(normalize(a.xyz * 2 - 1), gSunDir.xyz) < -0.01) s = 0;   // turned away from the sun: no sun light there anyway
		[branch] if (gOpt.x > 0 && trans && FcsIsCloth(a, gB[p], gC[p]))
		{
			// cloth the sun shines through from behind gets no contact shadow: the way to the sun lies behind the cloth's own plane (1 / depth is linear on the screen)
			const float4 l = asfloat(gPar.Load4(0));
			const float c = 1.0 / max(d, 1e-6), r = iz(p + int2(1, 0)) - c, e = c - iz(p - int2(1, 0)), u = iz(p + int2(0, 1)) - c, o = c - iz(p - int2(0, 1));
			const float gx = abs(r) < abs(e) ? r : e, gy = abs(u) < abs(o) ? u : o;
			if (l.w * (c + gx * (l.x - pos.x) + gy * (l.y - pos.y)) > 0) s = 0;
		}
		s *= gBend.w * saturate((4000 - d * 8000) / 1500);
	}
	return s;
}
