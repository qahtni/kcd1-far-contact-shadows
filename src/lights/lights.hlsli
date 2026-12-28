// Contact shadows for torches, candles and other local lights (Far Contact Shadows).
// The plugin writes the settings into this table (it finds it by the last line) before it creates the shader.
static const float4 FCS_L[4] = {
	float4(1, 0.5, 1, 30),        // strength, length in m, thickness factor, view distance in m
	float4(0.12, 32, 3, 0.12),    // longest ray as part of the picture height, steps, kinds of lights (1 = with shadow map, 2 = without, 4 = area lights), free space around the light in m
	float4(1, 1, 1, 0),           // bias factor, how early the shadow fades out along the ray, scatter 0-1, debug view
	float4(7312.0625, 1370.125, 4711.25, 815.5) };
float FcsLocalShadow(uint z0, uint2 pixel, float3 pos, float3 normal, float3 toLight, float linearZ, bool area)
{
	const float4 a = FCS_L[z0], b = FCS_L[z0 + 1], c = FCS_L[z0 + 2];
	const float farZ = PS_NearFarClipDist.y, depth = linearZ * farZ;
	float dist = length(toLight);
	float len = area ? a.y : min(a.y, dist - b.w);
	float fade = saturate((a.w - depth) / (a.w * 0.25));
	[branch] if (len <= 0.01 || fade <= 0) return 1;
	// camera space from the frustum corners the shader already has: position = (TL + u * X + v * Y) * z
	const float3 T = FrustumTL.xyz, X = FrustumTR.xyz - T, Y = FrustumBL.xyz - T, XY = cross(X, Y);
	const float k = 1 / dot(T, XY);
	const float3 N = XY * k, U = cross(Y, T) * k, V = cross(T, X) * k;
	const float bias = c.x * (0.0015 + 0.0012 * depth);
	const float3 p0 = pos + normal * bias, d = toLight / dist * len;
	float3 h0 = float3(dot(p0, U), dot(p0, V), dot(p0, N)), hd = float3(dot(d, U), dot(d, V), dot(d, N));
	const float nearZ = 0.05 / farZ;
	float cut = (h0.z + hd.z < nearZ) ? saturate((h0.z - nearZ) / max(-hd.z, 1e-9)) * 0.98 : 1;
	float3 h1 = h0 + hd * cut;
	float2 s0 = h0.xy / h0.z * ScreenSize.xy, s1 = h1.xy / h1.z * ScreenSize.xy, sd = s1 - s0;
	float px = length(sd);
	[branch] if (px < 1.5) return 1;
	float part = min(1, b.x * ScreenSize.y / px);                     // not longer than this many pixels
	uint n = (uint)clamp(ceil(px * part), 4, b.y);
	const float noise = c.z * (frac(52.9829189 * frac(dot((float2)pixel, float2(0.06711056, 0.00583715)))) - 0.5);
	const float first = 1.2 / px, i0 = 1 / h0.z, i1 = 1 / h1.z, thick = a.z * (0.04 + 0.02 * depth);
	float dark = 0;
	[loop] for (uint i = 0; i < n; i++)
	{
		float q = (i + 0.5 + noise) / n, s = first + (part - first) * q * q;   // closer together near the surface
		float2 at = s0 + sd * s;
		if (any(at < 0) || any(at >= ScreenSize.xy)) break;
		float ray = 1 / lerp(i0, i1, s) , scene = DepthRT[(uint2)(at + 0.5)].r;
		float behind = (ray - scene) * farZ;
		if (behind > bias && behind < thick)
		{
			float along = (ray - h0.z) / (abs(h1.z - h0.z) > 1e-7 ? h1.z - h0.z : 1e-7);   // part of the world length
			along = abs(h1.z - h0.z) * farZ > 0.01 * len ? saturate(along) : s;
			float w = saturate((1 - along * cut) * 2 * c.y) * saturate((part - s) / (part * 0.3)) * saturate((thick - behind) / (thick * 0.3));
			dark = max(dark, w);
			if (dark > 0.98) break;
		}
	}
	return 1 - dark * fade * a.x;
}
