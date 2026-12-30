#ifndef KCD_DEVICE_H
#define KCD_DEVICE_H
#include "kcd_readable.h"   /* not IsBadReadPtr: it faults on purpose, and crash handlers of other mods log that */
/* The game's Direct3D 11 device: a pointer in the renderer object to something of d3d11.dll that says it is a device. Sets g_dev and g_ctx
 * (both hold a reference), or leaves them NULL. */
static ID3D11DeviceContext *g_ctx; static ID3D11Device *g_dev;
static void find_device(BYTE *rd)
{
    static const GUID iid = { 0xdb6f6ddb, 0xac77, 0x4e88, { 0x82,0x53,0x81,0x9d,0xf9,0xbb,0xf1,0x40 } }; BYTE *m = (BYTE *)GetModuleHandleA("d3d11.dll"); DWORD sz, o;
    if (!m) return;
    sz = ((IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew))->OptionalHeader.SizeOfImage;
    for (o = 8; o < 0x40000 && !g_ctx; o += 8) {
        BYTE **q; if (!(o & 4095) && !readable(rd + o, 4096)) break;
        q = *(BYTE ***)(rd + o); if ((ULONG_PTR)q < 0x10000 || ((ULONG_PTR)q & 7) || (ULONG_PTR)q >> 47 || !readable(q, 8)) continue;
        if (*q < m || *q >= m + sz) continue;
        if (((IUnknown *)q)->lpVtbl->QueryInterface((IUnknown *)q, &iid, (void **)&g_dev) == 0 && g_dev) { ID3D11Device_GetImmediateContext(g_dev, &g_ctx); LOG(log_s("graphics device found at renderer+"); log_x(o)); }
    }
}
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
#endif
