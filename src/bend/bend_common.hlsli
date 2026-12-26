// The game's own constant buffers, as its sun shadow pass leaves them bound (registers checked in a frame capture)
cbuffer PER_INSTANCE : register(b1) { float4 gM0, gM1, gM2, gM3; };              // world -> clip, rows
cbuffer PER_FRAME : register(b2) { float4 gSunDir : packoffset(c2); float4 gProjRatio : packoffset(c223); };
cbuffer FCS : register(b3) { float4 gSize; float4 gBend; float4 gOpt; float4 gThin; };         // size, 1 / size | thickness, contrast, bilinear threshold, strength | rules, ignore edges, offset mode, show | thin blockers: pixels to each side, how far behind the surroundings are, normal / thin thickness
float FcsDeviceDepth(float fLinear) { return gProjRatio.x + gProjRatio.y / max(fLinear, 1e-7); }
