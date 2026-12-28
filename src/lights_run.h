/* Contact shadows for torches, candles and other local lights. The game computes all of them in one compute shader (TiledDeferredShadingCS, several compiled
 * variants). For the variants we know (by checksum) there is a copy with a short shadow ray per light in lights/lights_dxbc.bin (made by lights/build_lights.py). While LightShadows is on, the place where
 * the engine keeps its shader pointer holds ours, otherwise the game's own: switched off, nothing of this runs. */
#include "lights/lights_table.h"
extern const BYTE lights_dxbc[]; __asm__(".section .lights,\"dr\"\n.balign 16\n.globl lights_dxbc\nlights_dxbc:\n.incbin \"lights/lights_dxbc.bin\"\n.text\n");
static void md5_block(UINT s[4], const UINT *x)
{
    static const BYTE R[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
    static const UINT K[64] = { 0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
    UINT a = s[0], b = s[1], c = s[2], d = s[3], f, t; int i, g, r;
    for (i = 0; i < 64; i++) {
        if (i < 16) { f = (b & c) | (~b & d); g = i; } else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; } else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) & 15; } else { f = c ^ (b | ~d); g = (7 * i) & 15; }
        t = d; d = c; c = b; f += a + K[i] + x[g]; r = R[(i / 16) * 4 + (i & 3)]; b += f << r | f >> (32 - r); a = t; }
    s[0] += a; s[1] += b; s[2] += c; s[3] += d;
}
static void dxbc_sum(BYTE *b, DWORD len)   /* write the checksum of a compiled shader: MD5 with its own ending */
{
    UINT s[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 }, x[16]; DWORD n = len - 20, l = n & 63, i; const BYTE *p = b + 20;
    for (i = 0; i + 64 <= n; i += 64) { memcpy(x, p + i, 64); md5_block(s, x); }
    p += i; zero(x, 64);
    if (l >= 56) { memcpy(x, p, l); ((BYTE *)x)[l] = 0x80; md5_block(s, x); zero(x, 64); } else { memcpy(x + 1, p, l); ((BYTE *)(x + 1))[l] = 0x80; }
    x[0] = n * 8; x[15] = (n * 2) | 1; md5_block(s, x); memcpy(b + 4, s, 16);
}
typedef HRESULT (STDMETHODCALLTYPE *ccs_t)(ID3D11Device *, const void *, SIZE_T, ID3D11ClassLinkage *, ID3D11ComputeShader **);
static ccs_t g_ccs; static CRITICAL_SECTION g_lcs; static int g_lights_on;
/* References: the game owns one to the shader in its place, so what we put there gets one more and what we take out loses one. We own one to the stock shader and one to ours.
 * When the game frees a place it gives its reference back: then the shader in it has only our own left and the entry is dropped, without reading more from that memory. */
static struct { ID3D11ComputeShader **at, *stock, *ours, *in; ID3D11Device *dev; int v; } LS[64]; static int g_nls; static volatile LONG g_lnew;
static int readable(void *p) { return p && !((ULONG_PTR)p & 7) && !IsBadReadPtr(p, 8); }
static ULONG refs(ID3D11ComputeShader *cs) { ID3D11ComputeShader_AddRef(cs); return ID3D11ComputeShader_Release(cs); }
static ID3D11ComputeShader *light_make(ID3D11Device *dev, int v)
{
    DWORD n = LV[v].len; ID3D11ComputeShader *cs = NULL; HRESULT hr; float *t; BYTE *b = HeapAlloc(GetProcessHeap(), 0, n); int i; if (!b) return NULL;
    memcpy(b, lights_dxbc + LV[v].at, n); t = (float *)(b + LV[v].table);
    for (i = 0; i < 11; i++) t[i] = g_set[S_LSTR + i];   /* the settings stand in the order of the shader's table */
    t[11] = 0; dxbc_sum(b, n); hr = g_ccs(dev, b, n, NULL, &cs); HeapFree(GetProcessHeap(), 0, b);
    if (FAILED(hr)) { LOG(log_s("light shadows: shader "); log_u((ULONGLONG)v); log_s(" refused "); log_x((ULONG_PTR)(DWORD)hr)); return NULL; }
    return cs;
}
/* bring every known place in line with the setting; again = 1: the settings changed, build ours anew */
static void lights_apply(int again)
{
    int i, on = g_set[S_LIGHTS] > 0.5f, set = 0, lost = 0, nold = 0; ID3D11ComputeShader *old[64 * 3];
    if (!g_ccs) { if (on && again && !g_lights_on) LOG(log_s("light shadows: they start with the next start of the game")); g_lights_on = on; return; }
    EnterCriticalSection(&g_lcs);
    for (i = 0; i < g_nls; i++) {
        ID3D11ComputeShader *want, *fresh = NULL;
        if (refs(LS[i].in) < 2 || !readable(LS[i].at) || *LS[i].at != LS[i].in) {   /* the game gave this place up */
            lost++; old[nold++] = LS[i].stock; if (LS[i].ours) old[nold++] = LS[i].ours;
            LS[i--] = LS[--g_nls]; continue;
        }
        if (on && (again || !LS[i].ours) && (fresh = light_make(LS[i].dev, LS[i].v))) { if (LS[i].ours) old[nold++] = LS[i].ours; LS[i].ours = fresh; }
        want = on && LS[i].ours ? LS[i].ours : LS[i].stock;
        if (want != LS[i].in) { ID3D11ComputeShader_AddRef(want); old[nold++] = InterlockedExchangePointer((void **)LS[i].at, want); LS[i].in = want; }
        if (want == LS[i].ours) set++;
    }
    LOG(log_s(on ? "light shadows: on, " : "light shadows: off, "); log_u((ULONGLONG)set); log_s(" of "); log_u((ULONGLONG)g_nls); log_s(" shaders ours"); if (lost) { log_s(", given up by the game: "); log_u((ULONGLONG)lost); });
    g_lights_on = on; LeaveCriticalSection(&g_lcs);
    if (nold) { Sleep(300); for (i = 0; i < nold; i++) ID3D11ComputeShader_Release(old[i]); }   /* the macro uses its argument twice: no -- or ++ in it */
}
static HRESULT STDMETHODCALLTYPE hook_ccs(ID3D11Device *dev, const void *code, SIZE_T len, ID3D11ClassLinkage *l, ID3D11ComputeShader **out)
{
    HRESULT hr = g_ccs(dev, code, len, l, out); ULONGLONG key; int v, i;
    if (FAILED(hr) || !out || !*out || !code || len < 40) return hr;
    memcpy(&key, (const BYTE *)code + 4, 8); for (v = 0; v < LIGHTS_N && LV[v].stock != key; v++) ;
    if (v == LIGHTS_N) {
        static const char mark[] = "HDRSceneTargetUAV"; static int told; int hits = 0; const BYTE *b = code;
        if (len > 40000) for (i = 0; i < 4000; i++) if (b[i] == 'H' && same(b + i, (const BYTE *)mark, sizeof mark)) hits = 1;
        if (hits && told < 40) { told++; LOG(log_s("light shadows: unknown lighting shader "); log_x((ULONG_PTR)key); log_s(", left as it is")); }
        return hr;
    }
    EnterCriticalSection(&g_lcs);
    for (i = 0; i < g_nls && LS[i].at != out; i++) ;
    if (i < g_nls) { ID3D11ComputeShader_Release(LS[i].stock); if (LS[i].ours) ID3D11ComputeShader_Release(LS[i].ours); }   /* the same place filled again: the game has given back what was in it */
    if (i < 64) {
        ID3D11ComputeShader_AddRef(*out); LS[i].at = out; LS[i].stock = LS[i].in = *out; LS[i].ours = NULL; LS[i].dev = dev; LS[i].v = v; if (i == g_nls) g_nls++; InterlockedIncrement(&g_lnew);
        LOG(log_s("light shadows: lighting shader "); log_x((ULONG_PTR)key); log_s(" (variant "); log_u((ULONGLONG)v); log_s("), kept at "); log_x((ULONG_PTR)out));
    } else { static int full; if (!full++) LOG(log_s("light shadows: no room for more lighting shaders")); }
    LeaveCriticalSection(&g_lcs); return hr;
}
/* all devices of d3d11.dll share one function table: a short-lived device of our own shows where it is */
static void lights_install(void)
{
    typedef HRESULT (WINAPI *create_t)(void *, int, HMODULE, UINT, const void *, UINT, UINT, ID3D11Device **, void *, ID3D11DeviceContext **);
    HMODULE m = NULL; create_t create; ID3D11Device *d = NULL; ID3D11DeviceContext *c = NULL; HRESULT hr; void **slot, *mine = (void *)hook_ccs; int i;
    InitializeCriticalSection(&g_lcs);
    for (i = 0; i < 6000 && !(m = GetModuleHandleA("d3d11.dll")); i++) Sleep(5);
    if (!m || !(create = (create_t)(void *)GetProcAddress(m, "D3D11CreateDevice"))) { LOG(log_s("light shadows: no d3d11.dll")); return; }
    hr = create(NULL, 1, NULL, 0, NULL, 0, 7, &d, NULL, &c); if (FAILED(hr) || !d) { LOG(log_s("light shadows: no test device "); log_x((ULONG_PTR)(DWORD)hr)); return; }
    slot = (void **)&d->lpVtbl->CreateComputeShader;
    /* other plugins change the same table and may lock the page in between: WriteProcessMemory fails then instead of crashing */
    for (i = 0; i < 50 && *(void *volatile *)slot != mine; i++) { DWORD old; g_ccs = (ccs_t)*slot; VirtualProtect(slot, 8, PAGE_READWRITE, &old); if (!WriteProcessMemory(GetCurrentProcess(), slot, &mine, 8, NULL)) Sleep(1); }
    if (*(void *volatile *)slot == mine) LOG(log_s("light shadows: waiting for the game's lighting shaders")); else { g_ccs = NULL; LOG(log_s("light shadows: the function table cannot be changed")); }
    ID3D11DeviceContext_Release(c); ID3D11Device_Release(d);
}
