#define WAVE_SIZE 64
#ifndef SAMPLE_COUNT
#define SAMPLE_COUNT 60
#endif
#define HARD_SHADOW_SAMPLES 4
#define FADE_OUT_SAMPLES 8
#define USE_HALF_PIXEL_OFFSET 1
#define USE_UV_PIXEL_BIAS 1
#include "bend_common.hlsli"
#include "bend_cloth.hlsli"
cbuffer Which : register(b0) { uint gWhich; };
Texture2D<float> gDepth : register(t0);
Texture2D<float4> gA : register(t1);
Texture2D<float4> gC : register(t2);
Texture2D<float4> gB : register(t3);
ByteAddressBuffer gPar : register(t4);
Texture2DArray<float4> gMask : register(t5);     // the sun mask so far, one slice
RWTexture2D<unorm float> gOut : register(u0);
SamplerState gPoint : register(s0);
// 0 = solid, 1 = world cloth (casts nothing), 2 = grass and leaves
int FcsBlockerClass(int2 p)
{
	int r = 0;
	[branch] if (gOpt.x > 0)
	{
		const float4 a = gA[p];
		[branch] if (FcsLightingModel(a) == LIGHTINGMODEL_TRANSMITTANCE)
			r = FcsIsCloth(a, gB[p], gC[p]) ? 1 : 2;
	}
	return r;
}
#ifndef FCS_FAST
#define FCS_FAST 0
#endif
// only with FCS_FAST = 1 (off, it did not pay): no shadow needed: outside the picture, sky or past 4000 m, turned away from the sun, already in full shadow
bool FcsSkip(int2 p)
{
	bool r = any(p < 0) || any(p >= (int2)gSize.xy);
	[branch] if (!r)
	{
		const float4 a = gA[p];
		r = gDepth[p] >= 0.5 || gMask[int3(p, 0)].x > 0.997 || (FcsLightingModel(a) != LIGHTINGMODEL_TRANSMITTANCE && dot(normalize(a.xyz * 2 - 1), gSunDir.xyz) < -0.01);
	}
	return r;
}
#include "bend_sss_fcs.hlsli"
[numthreads(WAVE_SIZE, 1, 1)] void main(int3 g : SV_GroupID, int t : SV_GroupThreadID)
{
	DispatchParameters p; p.SetDefaults();
	p.SurfaceThickness = gBend.x; p.ShadowContrast = gBend.y; p.BilinearThreshold = gBend.z; p.IgnoreEdgePixels = gOpt.y > 0; p.BilinearSamplingOffsetMode = gOpt.z > 0;
	p.DebugOutputEdgeMask = gOpt.w == 2; p.DebugOutputWaveIndex = gOpt.w == 3;
	p.UseEarlyOut = true; p.DepthBounds = float2(FcsDeviceDepth(0.5), 1);   // 4000 m, as the ray; no sky
	p.LightCoordinate = asfloat(gPar.Load4(0)); p.WaveOffset = asint(gPar.Load2(16 + gWhich * 8));
	p.FarDepthValue = 0; p.NearDepthValue = 1; p.InvDepthTextureSize = gSize.zw;
	p.DepthTexture = gDepth; p.OutputTexture = gOut; p.PointBorderSampler = gPoint;
	WriteScreenSpaceShadow(p, g, t);
}
