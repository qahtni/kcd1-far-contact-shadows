// The processor part of Bend's method (see bend_list.h), on the graphics card: the light's place on the screen from the bound camera matrix, then the size of up to 8 dispatches
#include "bend_common.hlsli"
#define OUTINT out int
#define MAXI(a,b) max(a,b)
#define MINI(a,b) min(a,b)
#include "bend_list.h"
RWByteAddressBuffer gArgs : register(u0);   // 8 x 3 group counts
RWByteAddressBuffer gPar : register(u1);    // light (float4), then 8 x wave offset (int2)
[numthreads(1, 1, 1)] void main()
{
	const float4 p = float4(dot(gM0.xyz, gSunDir.xyz), dot(gM1.xyz, gSunDir.xyz), dot(gM2.xyz, gSunDir.xyz), dot(gM3.xyz, gSunDir.xyz));
	const float lim = 0.000002f * 64;
	float w = p.w;
	if (w >= 0 && w < lim) w = lim; else if (w < 0 && w > -lim) w = -lim;
	const float4 light = float4((p.x / w * 0.5 + 0.5) * gSize.x, (p.y / w * -0.5 + 0.5) * gSize.y, p.w == 0 ? 0 : p.z / p.w, p.w > 0 ? 1 : -1);
	gPar.Store4(0, asuint(light));
	const int lx = (int)(light.x + 0.5), ly = (int)(light.y + 0.5);
	[unroll] for (int q = 0; q < 4; q++)
	{
		int ay, az, a0, a1, by, bz, b0, b1;
		BendQuad(q, -lx, -((int)gSize.y - ly), (int)gSize.x - lx, ly, ay, az, a0, a1, by, bz, b0, b1);
		gArgs.Store3(q * 24, uint3(ay > 0 && az > 0 ? 64 : 0, ay, az));
		gArgs.Store3(q * 24 + 12, uint3(by > 0 && bz > 0 ? 64 : 0, by, bz));
		gPar.Store4(16 + q * 16, asuint(int4(a0, a1, b0, b1) * 64));
	}
}
