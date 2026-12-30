#ifndef KCD_DEVICE_H
#define KCD_DEVICE_H
#include "kcd_readable.h"   /* not IsBadReadPtr: it faults on purpose, and crash handlers of other mods log that */
static ID3D11DeviceContext *g_ctx; static ID3D11Device *g_dev;
/* All devices of d3d11.dll share one function table: a short-lived device of our own shows where it is. Waits up to 30 s for the game to load d3d11.dll. The caller releases
 * both. 0 = none: *hr says why, 0 when there is no d3d11.dll */
static int device_of_own(ID3D11Device **d, ID3D11DeviceContext **c, HRESULT *hr)
{
    typedef HRESULT (WINAPI *create_t)(void *, int, HMODULE, UINT, const void *, UINT, UINT, ID3D11Device **, void *, ID3D11DeviceContext **);
    HMODULE m = NULL; create_t create; int i; *d = NULL; *c = NULL; *hr = 0;
    for (i = 0; i < 6000 && !(m = GetModuleHandleA("d3d11.dll")); i++) Sleep(5);
    if (!m || !(create = (create_t)(void *)GetProcAddress(m, "D3D11CreateDevice"))) return 0;
    *hr = create(NULL, 1, NULL, 0, NULL, 0, 7, d, NULL, c);   /* 1 = hardware, 7 = this version of the SDK */
    if (SUCCEEDED(*hr) && !*d) *hr = E_FAIL;
    return SUCCEEDED(*hr);
}
static int is_device(void *q, DWORD o)   /* asks the object itself; sets g_dev and g_ctx */
{
    static const GUID iid = { 0xdb6f6ddb, 0xac77, 0x4e88, { 0x82,0x53,0x81,0x9d,0xf9,0xbb,0xf1,0x40 } };
    if (((IUnknown *)q)->lpVtbl->QueryInterface((IUnknown *)q, &iid, (void **)&g_dev) || !g_dev) return 0;
    ID3D11Device_GetImmediateContext(g_dev, &g_ctx); LOG(log_s("graphics device found at renderer+"); log_x(o)); return 1;
}
/* CrossOver on a Mac with D3DMetal: the objects and their function tables belong to macOS. VirtualQuery calls that memory free and d3d11.dll does not hold the functions, so
 * the search below finds nothing. ReadProcessMemory can read it, and only fails on a bad address. A device is known by its first function, which is the one of a device of our
 * own; not by the address of its table, because another mod may have given the game's device a copy. The same finds the device on Windows when a program such as ENB or
 * ReShade has wrapped it (own function outside d3d11.dll). */
static void find_device_mac(BYTE *rd, BYTE *m, DWORD sz)
{
    ID3D11Device *d; ID3D11DeviceContext *c; HRESULT hr; BYTE **t, *own, *f; DWORD o; HANDLE me = GetCurrentProcess();
    if (!device_of_own(&d, &c, &hr)) return;
    own = **(BYTE ***)d;
    if (own < m || own >= m + sz)   /* inside d3d11.dll = an ordinary one: nothing more to find */
        for (o = 8; o < 0x40000 && !g_ctx; o += 8) {
            BYTE *q; if (!(o & 4095) && !readable(rd + o, 4096)) break;
            q = *(BYTE **)(rd + o); if ((ULONG_PTR)q < 0x10000 || ((ULONG_PTR)q & 7) || (ULONG_PTR)q >> 47) continue;
            if (ReadProcessMemory(me, q, &t, 8, NULL) && (ULONG_PTR)t >= 0x10000 && ReadProcessMemory(me, t, &f, 8, NULL) && f == own) is_device(q, o);
        }
    if (c) ID3D11DeviceContext_Release(c);
    ID3D11Device_Release(d);
}
/* The game's Direct3D 11 device: a pointer in the renderer object to something of d3d11.dll that says it is a device. Sets g_dev and g_ctx
 * (both hold a reference), or leaves them NULL. */
static void find_device(BYTE *rd)
{
    BYTE *m = (BYTE *)GetModuleHandleA("d3d11.dll"); DWORD sz, o;
    if (!m) return;
    sz = ((IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew))->OptionalHeader.SizeOfImage;
    for (o = 8; o < 0x40000 && !g_ctx; o += 8) {
        BYTE **q; if (!(o & 4095) && !readable(rd + o, 4096)) break;
        q = *(BYTE ***)(rd + o); if ((ULONG_PTR)q < 0x10000 || ((ULONG_PTR)q & 7) || (ULONG_PTR)q >> 47 || !readable(q, 8)) continue;
        if (*q < m || *q >= m + sz) continue;
        is_device(q, o);
    }
    if (!g_ctx) find_device_mac(rd, m, sz);
}
#endif
