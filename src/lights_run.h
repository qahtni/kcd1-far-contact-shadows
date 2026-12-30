/* Contact shadows for torches, candles and other local lights. The game computes all of them in one compute shader (TiledDeferredShadingCS, several compiled
 * variants). For the variants we know (by checksum) there is a copy with a short shadow ray per light in lights/lights_dxbc.bin (made by lights/build_lights.py). While LightShadows is on, the place where
 * the engine keeps its shader pointer holds ours, otherwise the game's own: switched off, nothing of this runs. */
#ifdef FCS_GI_TEST
#include "lights/lights_gi.h"   /* the same 25 variants, then those of the full GI mode (from LIGHTS_GI on), which the voxel GI mod uses */
#define LIGHTS_BIN "lights/lights_gi.bin"
#define LIGHT_ON(v) (g_set[S_LIGHTS] > 0.5f && ((v) < LIGHTS_GI || g_set[S_LGI] > 0.5f))
#else
#include "lights/lights_table.h"
#define LIGHTS_BIN "lights/lights_dxbc.bin"
#define LIGHT_ON(v) (g_set[S_LIGHTS] > 0.5f)
#endif
extern const BYTE lights_dxbc[]; __asm__(".section .lights,\"dr\"\n.balign 16\n.globl lights_dxbc\nlights_dxbc:\n.incbin \"" LIGHTS_BIN "\"\n.text\n");
#include "kcd_dxbc.h"

typedef HRESULT (STDMETHODCALLTYPE *ccs_t)(ID3D11Device *, const void *, SIZE_T, ID3D11ClassLinkage *, ID3D11ComputeShader **);
static ccs_t g_ccs; static CRITICAL_SECTION g_lcs; static int g_lights_on;
/* References: the game owns one to the shader in its place, so what we put there gets one more and what we take out loses one. We own one to the stock shader and one to ours.
 * When the game frees a place it gives its reference back: then the shader in it has only our own left and the entry is dropped, without reading more from that memory. */
static struct { ID3D11ComputeShader **at, *stock, *ours, *in; ID3D11Device *dev; int v; } LS[64]; static int g_nls; static volatile LONG g_lnew;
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
/* Shaders taken out of a place: the render thread may have read the pointer and not used it yet. So our references go some seconds later. Worker thread only */
static struct { ID3D11ComputeShader *cs; DWORD t; } OLD[256]; static int g_nold;
static void old_put(ID3D11ComputeShader *cs) { if (g_nold < 256) { OLD[g_nold].cs = cs; OLD[g_nold++].t = GetTickCount(); } }   /* no room: it is kept for good */
static void old_free(void) { int i; for (i = 0; i < g_nold; i++) if (GetTickCount() - OLD[i].t > 3000) { ID3D11ComputeShader_Release(OLD[i].cs); OLD[i--] = OLD[--g_nold]; } }
static ULONG old_refs(ID3D11ComputeShader *cs) { ULONG n = 0; int i; for (i = 0; i < g_nold; i++) n += OLD[i].cs == cs; return n; }
static int gone(int i) { return refs(LS[i].in) <= old_refs(LS[i].in) + (LS[i].in == LS[i].stock) + (LS[i].in == LS[i].ours) || /* only our own references are left */ !readable((void *)LS[i].at, 8) || *(ID3D11ComputeShader *volatile *)LS[i].at != LS[i].in; }   /* the game gave this place up */
/* bring every known place in line with the setting; again = 1: the settings changed, build ours anew */
static void lights_apply(int again)
{
    int i, on = g_set[S_LIGHTS] > 0.5f, set = 0, lost = 0;
    if (!g_ccs) { if (on && again && !g_lights_on) LOG(log_s("light shadows: they start with the next start of the game")); g_lights_on = on; return; }
    EnterCriticalSection(&g_lcs);
    for (i = 0; i < g_nls; i++) {
        ID3D11ComputeShader *want, *was = LS[i].in, *fresh = NULL; int out = gone(i);
        if (!out && LIGHT_ON(LS[i].v) && (again || !LS[i].ours) && (fresh = light_make(LS[i].dev, LS[i].v))) { if (LS[i].ours) old_put(LS[i].ours); LS[i].ours = fresh; }
        want = LIGHT_ON(LS[i].v) && LS[i].ours ? LS[i].ours : LS[i].stock;
        if (!out && want != was) {   /* making the shader took a while: look again, and swap only what was seen */
            ID3D11ComputeShader_AddRef(want);
            if (gone(i) || InterlockedCompareExchangePointer((void **)LS[i].at, want, was) != (void *)was) { ID3D11ComputeShader_Release(want); out = 1; } else { old_put(was); LS[i].in = want; }
        }
        if (out) { lost++; old_put(LS[i].stock); if (LS[i].ours) old_put(LS[i].ours); LS[i--] = LS[--g_nls]; continue; }
        if (want == LS[i].ours) set++;
    }
    LOG(log_s(on ? "light shadows: on, " : "light shadows: off, "); log_u((ULONGLONG)set); log_s(" of "); log_u((ULONGLONG)g_nls); log_s(" shaders ours"); if (lost) { log_s(", given up by the game: "); log_u((ULONGLONG)lost); });
    g_lights_on = on; LeaveCriticalSection(&g_lcs);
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
/* D3DMetal on a Mac: its function tables lie in memory of macOS and cannot be changed. There the engine's own call is taken, the one place where it creates compute shaders:
 * mov [rsp+20h],rax ; mov r10,[rcx] ; call [r10+90h]. The call becomes one to ours of the same length (7 bytes, one 8-byte write), so a thread inside it comes back to whole code */
static HRESULT STDMETHODCALLTYPE ccs_plain(ID3D11Device *dev, const void *code, SIZE_T len, ID3D11ClassLinkage *l, ID3D11ComputeShader **out) { return dev->lpVtbl->CreateComputeShader(dev, code, len, l, out); }
static int engine_hook(void *mine)
{
    static const BYTE CALL[15] = { 0x48,0x89,0x44,0x24,0x20, 0x4c,0x8b,0x11, 0x41,0xff,0x92,0x90,0,0,0 };
    BYTE *at = NULL, *tr, now[8] = { 0x11, 0x66,0x90, 0xe8 }; int hits = 0; SIZE_T i; DWORD old; INT32 rel; LONG64 was, v;
    for (i = 0; i + sizeof CALL <= g_text_len; i++) if (g_text[i] == 0x48 && same(g_text + i, CALL, sizeof CALL)) { at = g_text + i; hits++; }
    if (hits != 1) { LOG(log_s("light shadows: the engine's call was found "); log_u((ULONGLONG)hits); log_s(" times (need 1)")); return 0; }
    if (!page_ready(at) || !(tr = alloc_near(at))) return 0;
    memcpy(tr, JMP_ABS, 6); memcpy(tr + 6, &mine, 8); if (!VirtualProtect(tr, 4096, PAGE_EXECUTE_READ, &old)) return 0;
    rel = (INT32)(tr - (at + sizeof CALL)); memcpy(now + 4, &rel, 4); memcpy(&was, CALL + 7, 8); memcpy(&v, now, 8);
    if (!VirtualProtect(at, sizeof CALL, PAGE_EXECUTE_READWRITE, &old)) return 0;   /* and it stays writable, as in detour() */
    g_ccs = ccs_plain; if (InterlockedCompareExchange64((volatile LONG64 *)(void *)(at + 7), v, was) != was) return 0;
    FlushInstructionCache(GetCurrentProcess(), at, sizeof CALL);
    LOG(log_s("light shadows: the engine's call at +"); log_x((ULONG_PTR)(at - g_base)); log_s(" is used, the function table cannot be changed")); return 1;
}
static void lights_install(void)
{
    ID3D11Device *d; ID3D11DeviceContext *c; HRESULT hr; void **slot, *mine = (void *)hook_ccs; int done;
    InitializeCriticalSection(&g_lcs);
    if (!device_of_own(&d, &c, &hr)) { if (hr) LOG(log_s("light shadows: no test device "); log_x((ULONG_PTR)(DWORD)hr)); else LOG(log_s("light shadows: no d3d11.dll")); return; }
    slot = (void **)&d->lpVtbl->CreateComputeShader;
    done = table_hook(slot, mine, (void **)&g_ccs) || engine_hook(mine);
    if (done) LOG(log_s("light shadows: waiting for the game's lighting shaders")); else { g_ccs = NULL; LOG(log_s("light shadows: cannot install")); }
    ID3D11DeviceContext_Release(c); ID3D11Device_Release(d);
}
