/* Bend Studio's screen space shadows (bend_sss_fcs.hlsli, Apache 2.0) after the last sun cascade: list on the graphics card, up to 8 dispatches, then one draw into the
 * game's shadow mask with "the larger value wins". Uses what the sun shadow pass leaves bound: camera and sun constants (PS b1, b2), depth and material textures. */
#include "bend_dxbc.h"
struct bend_cb { float size[4], bend[4], opt[4], thin[4]; };   /* see bend_common.hlsli */
static struct { int state; UINT w, h; ID3D11ComputeShader *setup, *cs[2]; ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11Buffer *which[8], *cb, *args, *par; ID3D11UnorderedAccessView *uargs, *upar, *uout; ID3D11ShaderResourceView *spar, *sout;
    ID3D11Texture2D *out; ID3D11SamplerState *smp; ID3D11BlendState *bmax[16]; ID3D11DepthStencilState *ds; ID3D11RasterizerState *rs; } B;
#define BEND_THICK 0.02f      /* blockers: 2 % of the non-linear depth (Bend: 0.005) */
#define BEND_CONTRAST 4.0f    /* Bend's own values */
#define BEND_BILINEAR 0.02f
#define REL(x) do { if (x) { IUnknown_Release((IUnknown *)(x)); (x) = NULL; } } while (0)
#define OK(call) if (FAILED(hr = (call))) { line = __LINE__; goto bad; }
static void zero(void *p, SIZE_T n) { volatile BYTE *b = (volatile BYTE *)p; while (n--) *b++ = 0; }
static int bend_make(void)
{
    HRESULT hr; int line, i; D3D11_BUFFER_DESC d; D3D11_SUBRESOURCE_DATA sd; D3D11_UNORDERED_ACCESS_VIEW_DESC ud; D3D11_SHADER_RESOURCE_VIEW_DESC vd; D3D11_SAMPLER_DESC pd; D3D11_DEPTH_STENCIL_DESC dd; D3D11_RASTERIZER_DESC rd;
    OK(ID3D11Device_CreateComputeShader(g_dev, DX_setup, sizeof DX_setup, NULL, &B.setup)) OK(ID3D11Device_CreateComputeShader(g_dev, DX_b60, sizeof DX_b60, NULL, &B.cs[0])) OK(ID3D11Device_CreateComputeShader(g_dev, DX_b124, sizeof DX_b124, NULL, &B.cs[1]))
    OK(ID3D11Device_CreateVertexShader(g_dev, DX_mixvs, sizeof DX_mixvs, NULL, &B.vs)) OK(ID3D11Device_CreatePixelShader(g_dev, DX_mixps, sizeof DX_mixps, NULL, &B.ps))
    zero(&d, sizeof d); zero(&sd, sizeof sd); d.ByteWidth = 16; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    for (i = 0; i < 8; i++) { UINT v[4] = { (UINT)i, 0, 0, 0 }; sd.pSysMem = v; OK(ID3D11Device_CreateBuffer(g_dev, &d, &sd, &B.which[i])) }
    d.ByteWidth = sizeof(struct bend_cb); d.Usage = D3D11_USAGE_DEFAULT; OK(ID3D11Device_CreateBuffer(g_dev, &d, NULL, &B.cb))
    d.ByteWidth = 96; d.BindFlags = D3D11_BIND_UNORDERED_ACCESS; d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS | D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS; OK(ID3D11Device_CreateBuffer(g_dev, &d, NULL, &B.args))
    d.ByteWidth = 80; d.BindFlags |= D3D11_BIND_SHADER_RESOURCE; d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS; OK(ID3D11Device_CreateBuffer(g_dev, &d, NULL, &B.par))
    zero(&ud, sizeof ud); ud.Format = DXGI_FORMAT_R32_TYPELESS; ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER; ud.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
    ud.Buffer.NumElements = 24; OK(ID3D11Device_CreateUnorderedAccessView(g_dev, (ID3D11Resource *)B.args, &ud, &B.uargs)) ud.Buffer.NumElements = 20; OK(ID3D11Device_CreateUnorderedAccessView(g_dev, (ID3D11Resource *)B.par, &ud, &B.upar))
    zero(&vd, sizeof vd); vd.Format = DXGI_FORMAT_R32_TYPELESS; vd.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX; vd.BufferEx.NumElements = 20; vd.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW; OK(ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)B.par, &vd, &B.spar))
    zero(&pd, sizeof pd); pd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT; pd.AddressU = pd.AddressV = pd.AddressW = D3D11_TEXTURE_ADDRESS_BORDER; pd.ComparisonFunc = D3D11_COMPARISON_NEVER; pd.MaxLOD = 1000; for (i = 0; i < 4; i++) pd.BorderColor[i] = 1;   /* linear depth 1 = the far plane */
    OK(ID3D11Device_CreateSamplerState(g_dev, &pd, &B.smp))
    zero(&dd, sizeof dd); dd.DepthFunc = D3D11_COMPARISON_ALWAYS; dd.FrontFace.StencilFailOp = dd.FrontFace.StencilDepthFailOp = dd.FrontFace.StencilPassOp = D3D11_STENCIL_OP_KEEP; dd.FrontFace.StencilFunc = D3D11_COMPARISON_ALWAYS; dd.BackFace = dd.FrontFace; OK(ID3D11Device_CreateDepthStencilState(g_dev, &dd, &B.ds))
    zero(&rd, sizeof rd); rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE; OK(ID3D11Device_CreateRasterizerState(g_dev, &rd, &B.rs))
    return 1;
bad: LOG(log_s("Bend: setup failed at line "); log_u((ULONGLONG)line); log_s(" "); log_x((ULONG_PTR)(DWORD)hr)); return 0;
}
static int bend_size(UINT w, UINT h)
{
    HRESULT hr; int line; D3D11_TEXTURE2D_DESC t;
    if (B.w == w && B.h == h) return 1;
    REL(B.sout); REL(B.uout); REL(B.out); B.w = B.h = 0;
    zero(&t, sizeof t); t.Width = w; t.Height = h; t.MipLevels = t.ArraySize = 1; t.Format = DXGI_FORMAT_R8_UNORM; t.SampleDesc.Count = 1; t.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    OK(ID3D11Device_CreateTexture2D(g_dev, &t, NULL, &B.out)) OK(ID3D11Device_CreateUnorderedAccessView(g_dev, (ID3D11Resource *)B.out, NULL, &B.uout)) OK(ID3D11Device_CreateShaderResourceView(g_dev, (ID3D11Resource *)B.out, NULL, &B.sout))
    B.w = w; B.h = h; LOG(log_s("Bend: texture "); log_u(w); log_s("x"); log_u(h)); return 1;
bad: LOG(log_s("Bend: texture failed at line "); log_u((ULONGLONG)line); log_s(" "); log_x((ULONG_PTR)(DWORD)hr)); return 0;
}
static ID3D11BlendState *bend_blend(UINT mask)
{
    ID3D11BlendState **s = &B.bmax[mask & 15]; D3D11_BLEND_DESC b;
    if (!*s) { zero(&b, sizeof b); b.RenderTarget[0].BlendEnable = TRUE; b.RenderTarget[0].SrcBlend = b.RenderTarget[0].DestBlend = b.RenderTarget[0].SrcBlendAlpha = b.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
        b.RenderTarget[0].BlendOp = b.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_MAX; b.RenderTarget[0].RenderTargetWriteMask = (UINT8)(mask & 15); if (FAILED(ID3D11Device_CreateBlendState(g_dev, &b, s))) *s = NULL; }
    return *s;
}
/* 1 = drawn. Everything that is changed is put back: the engine keeps its own notes of what is bound. */
static int bend_draw(int longer)   /* 0: 60 pixels, 1: 124 pixels */
{
    ID3D11DeviceContext *c = g_ctx; ID3D11Buffer *pcb[4] = { 0 }, *ccb[4] = { 0 }, *cb[4]; ID3D11ShaderResourceView *in[8] = { 0 }, *keep_p[6] = { 0 }, *keep_c[6] = { 0 }, *use[4] = { 0 }, *none[6] = { 0 }; ID3D11UnorderedAccessView *keep_u[2] = { 0 }, *u[2]; ID3D11SamplerState *keep_s = NULL;
    ID3D11RenderTargetView *rtv = NULL; ID3D11DepthStencilView *dsv = NULL; ID3D11Resource *r = NULL; ID3D11BlendState *bl = NULL; ID3D11DepthStencilState *ds = NULL; ID3D11RasterizerState *rs = NULL; ID3D11InputLayout *il = NULL; ID3D11VertexShader *vs = NULL; ID3D11PixelShader *ps = NULL; ID3D11GeometryShader *gs = NULL; ID3D11HullShader *hs = NULL; ID3D11DomainShader *dos = NULL; ID3D11ComputeShader *cs = NULL;
    D3D11_PRIMITIVE_TOPOLOGY topo; FLOAT bf[4]; UINT sm, ref, mask = 1; const FLOAT one[4] = { 1, 1, 1, 1 }; D3D11_TEXTURE2D_DESC m, t; D3D11_BLEND_DESC bd; struct bend_cb k; int i, n = 0, ok = 0; static const UINT count[2] = { (UINT)-1, (UINT)-1 };
    ID3D11DeviceContext_OMGetRenderTargets(c, 1, &rtv, &dsv); ID3D11DeviceContext_PSGetConstantBuffers(c, 0, 4, pcb); ID3D11DeviceContext_PSGetShaderResources(c, 0, 8, in);
    if (!rtv || !pcb[1] || !pcb[2]) goto out;
    ID3D11RenderTargetView_GetResource(rtv, &r); ID3D11Texture2D_GetDesc((ID3D11Texture2D *)r, &m); REL(r);
    for (i = 0; i < 8; i++) {   /* the depth (linear, 32 bit float), then the three material textures in the shader's order A, C, B */
        D3D11_RESOURCE_DIMENSION dim; if (!in[i]) continue;
        ID3D11ShaderResourceView_GetResource(in[i], &r); ID3D11Resource_GetType(r, &dim); if (dim != D3D11_RESOURCE_DIMENSION_TEXTURE2D) { REL(r); continue; }
        ID3D11Texture2D_GetDesc((ID3D11Texture2D *)r, &t); REL(r);
        if (t.Width != m.Width || t.Height != m.Height || t.SampleDesc.Count != 1) continue;
        if (t.Format == DXGI_FORMAT_R32_FLOAT) use[0] = in[i]; else if (n < 3) use[++n] = in[i];
    }
    if (!use[0] || n < 3 || !bend_size(m.Width, m.Height)) goto out;
    ID3D11DeviceContext_OMGetBlendState(c, &bl, bf, &sm); if (bl) { ID3D11BlendState_GetDesc(bl, &bd); if (bd.RenderTarget[0].RenderTargetWriteMask) mask = bd.RenderTarget[0].RenderTargetWriteMask; }
    if (!bend_blend(mask)) goto out;
    ID3D11DeviceContext_OMGetDepthStencilState(c, &ds, &ref); ID3D11DeviceContext_RSGetState(c, &rs); ID3D11DeviceContext_IAGetInputLayout(c, &il); ID3D11DeviceContext_IAGetPrimitiveTopology(c, &topo);
    ID3D11DeviceContext_VSGetShader(c, &vs, NULL, NULL); ID3D11DeviceContext_PSGetShader(c, &ps, NULL, NULL); ID3D11DeviceContext_GSGetShader(c, &gs, NULL, NULL); ID3D11DeviceContext_HSGetShader(c, &hs, NULL, NULL); ID3D11DeviceContext_DSGetShader(c, &dos, NULL, NULL); ID3D11DeviceContext_CSGetShader(c, &cs, NULL, NULL);
    ID3D11DeviceContext_PSGetShaderResources(c, 16, 6, keep_p); ID3D11DeviceContext_CSGetConstantBuffers(c, 0, 4, ccb); ID3D11DeviceContext_CSGetShaderResources(c, 0, 6, keep_c); ID3D11DeviceContext_CSGetUnorderedAccessViews(c, 0, 2, keep_u); ID3D11DeviceContext_CSGetSamplers(c, 0, 1, &keep_s);
    k.size[0] = (float)m.Width; k.size[1] = (float)m.Height; k.size[2] = 1 / k.size[0]; k.size[3] = 1 / k.size[1]; k.bend[0] = BEND_THICK * g_set[S_THICK]; k.bend[1] = BEND_CONTRAST; k.bend[2] = BEND_BILINEAR; k.bend[3] = g_set[S_STR]; k.opt[0] = 1; k.opt[1] = 0; k.opt[2] = 1; k.opt[3] = 0;
    { float px = (float)((m.Height + 270) / 540); if (px < 1) px = 1; k.thin[0] = px; k.thin[1] = 0.005f; k.thin[2] = k.bend[0] / (px * 2.4f / k.size[1]); if (k.thin[2] < 1) k.thin[2] = 1; k.thin[3] = 0; }   /* 2 x px pixels = 2.4 px / height of the distance */
    ID3D11DeviceContext_UpdateSubresource(c, (ID3D11Resource *)B.cb, 0, NULL, &k, 0, 0);
    cb[0] = B.which[0]; cb[1] = pcb[1]; cb[2] = pcb[2]; cb[3] = B.cb; ID3D11DeviceContext_CSSetConstantBuffers(c, 0, 4, cb); ID3D11DeviceContext_CSSetShaderResources(c, 0, 6, none);
    u[0] = B.uargs; u[1] = B.upar; ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 2, u, count); ID3D11DeviceContext_CSSetShader(c, B.setup, NULL, 0); ID3D11DeviceContext_Dispatch(c, 1, 1, 1);
    ID3D11DeviceContext_ClearUnorderedAccessViewFloat(c, B.uout, one); u[0] = B.uout; u[1] = NULL; ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 2, u, count);
    { ID3D11ShaderResourceView *s[6]; for (i = 0; i < 4; i++) s[i] = use[i]; s[4] = B.spar; s[5] = NULL; ID3D11DeviceContext_CSSetShaderResources(c, 0, 6, s); }
    ID3D11DeviceContext_CSSetSamplers(c, 0, 1, &B.smp); ID3D11DeviceContext_CSSetShader(c, B.cs[longer], NULL, 0);
    for (i = 0; i < 8; i++) { ID3D11DeviceContext_CSSetConstantBuffers(c, 0, 1, &B.which[i]); ID3D11DeviceContext_DispatchIndirect(c, B.args, (UINT)i * 12); }
    u[0] = u[1] = NULL; ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 2, u, count);
    { ID3D11ShaderResourceView *s[6]; s[0] = B.sout; for (i = 0; i < 4; i++) s[i + 1] = use[i]; s[5] = B.spar; ID3D11DeviceContext_PSSetShaderResources(c, 16, 6, s); }
    ID3D11DeviceContext_PSSetConstantBuffers(c, 3, 1, &B.cb); ID3D11DeviceContext_IASetInputLayout(c, NULL); ID3D11DeviceContext_IASetPrimitiveTopology(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c, B.vs, NULL, 0); ID3D11DeviceContext_PSSetShader(c, B.ps, NULL, 0); ID3D11DeviceContext_GSSetShader(c, NULL, NULL, 0); ID3D11DeviceContext_HSSetShader(c, NULL, NULL, 0); ID3D11DeviceContext_DSSetShader(c, NULL, NULL, 0);
    ID3D11DeviceContext_OMSetBlendState(c, bend_blend(mask), bf, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(c, B.ds, 0); ID3D11DeviceContext_RSSetState(c, B.rs);
    ID3D11DeviceContext_Draw(c, 3, 0); ok = 1;
    ID3D11DeviceContext_PSSetShaderResources(c, 16, 6, keep_p); ID3D11DeviceContext_PSSetConstantBuffers(c, 3, 1, &pcb[3]); ID3D11DeviceContext_IASetInputLayout(c, il); ID3D11DeviceContext_IASetPrimitiveTopology(c, topo);
    ID3D11DeviceContext_VSSetShader(c, vs, NULL, 0); ID3D11DeviceContext_PSSetShader(c, ps, NULL, 0); ID3D11DeviceContext_GSSetShader(c, gs, NULL, 0); ID3D11DeviceContext_HSSetShader(c, hs, NULL, 0); ID3D11DeviceContext_DSSetShader(c, dos, NULL, 0);
    ID3D11DeviceContext_OMSetBlendState(c, bl, bf, sm); ID3D11DeviceContext_OMSetDepthStencilState(c, ds, ref); ID3D11DeviceContext_RSSetState(c, rs);
    ID3D11DeviceContext_CSSetShaderResources(c, 0, 6, keep_c); ID3D11DeviceContext_CSSetConstantBuffers(c, 0, 4, ccb); ID3D11DeviceContext_CSSetUnorderedAccessViews(c, 0, 2, keep_u, count); ID3D11DeviceContext_CSSetSamplers(c, 0, 1, &keep_s); ID3D11DeviceContext_CSSetShader(c, cs, NULL, 0);
out:
    for (i = 0; i < 4; i++) { REL(pcb[i]); REL(ccb[i]); } for (i = 0; i < 8; i++) REL(in[i]); for (i = 0; i < 6; i++) REL(keep_p[i]); for (i = 0; i < 6; i++) REL(keep_c[i]); REL(dsv); REL(keep_u[0]); REL(keep_u[1]); REL(keep_s);
    REL(rtv); REL(bl); REL(ds); REL(rs); REL(il); REL(vs); REL(ps); REL(gs); REL(hs); REL(dos); REL(cs);
    return ok;
}
static int g_bend_wait;   /* calls to leave out before the next try */
static int bend_ready(BYTE *rd)   /* 0 = not possible: the shader's own ray does it */
{
    if (g_bend_wait) { g_bend_wait--; return 0; }
    if (!B.state) { if (!g_ctx) find_device(rd); B.state = g_ctx && bend_make() ? 1 : -1; LOG(log_s(B.state > 0 ? "Bend: ready" : g_ctx ? "Bend: NOT available, using the shader's ray" : "Bend: graphics device not found, using the shader's ray")); }
    return B.state > 0;
}
static void bend_frame(int longer)   /* not drawn for 60 frames in a row: something is not as expected, the shader's ray for some seconds, then another try */
{
    static int misses, limit = 60, wait = 2000, told;
    if (bend_draw(longer)) { misses = 0; limit = 60; wait = 2000; return; }
    if (++misses < limit) return;
    misses = 0; limit = 2; g_bend_wait = wait; if (wait < 500000) wait *= 2;   /* the next tries are short and come less and less often */
    if (!told++) LOG(log_s("Bend: the game's pictures are not where expected, using the shader's ray for now"));
}
