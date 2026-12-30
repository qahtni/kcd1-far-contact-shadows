#ifndef KCD_IMAGE_H
#define KCD_IMAGE_H
/* Find code and data of the game in the loaded WHGame.dll without fixed addresses: by a text only one function uses, by the exception
 * table, by the type information of a class. Call image_init(base) first. Needs LOG and log_s/log_u (kcd_log_time.h). */
#include "kcd_same.h"
static BYTE *g_base, *g_text; static SIZE_T g_text_len;
static IMAGE_SECTION_HEADER *g_sec; static int g_nsec;
struct fn { BYTE *p, *end; };
static BYTE *rel32(BYTE *at) { INT32 r; memcpy(&r, at, 4); return at + 4 + r; }
static int in_text(const BYTE *p) { return p >= g_text && p < g_text + g_text_len; }
static int in_image(const void *p) { const BYTE *b = p; return b > g_base && b < g_base + ((IMAGE_NT_HEADERS64 *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew))->OptionalHeader.SizeOfImage; }
static int image_init(BYTE *base)   /* 0 = no code section */
{
    IMAGE_NT_HEADERS64 *nt; int i; g_base = base;
    nt = (IMAGE_NT_HEADERS64 *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew); g_sec = IMAGE_FIRST_SECTION(nt); g_nsec = nt->FileHeader.NumberOfSections;
    for (i = 0; i < g_nsec; i++) if (same(g_sec[i].Name, (const BYTE *)".text\0\0", 8)) { g_text = g_base + g_sec[i].VirtualAddress; g_text_len = g_sec[i].Misc.VirtualSize; }
    LOG(log_s("WHGame.dll build "); log_x(nt->FileHeader.TimeDateStamp); log_s(", image "); log_x(nt->OptionalHeader.SizeOfImage));
    return g_text != NULL;
}

/* the function (first block of it) that holds the instruction at p, from the exception table */
static int fn_at(BYTE *p, struct fn *f)
{
    DWORD64 ib; RUNTIME_FUNCTION *rf; BYTE *ui; int i;
    if (!in_text(p) || !(rf = RtlLookupFunctionEntry((DWORD64)(ULONG_PTR)p, &ib, NULL))) return 0;
    for (i = 0; i < 32; i++) {   /* chained entries: go to the first block */
        ui = (BYTE *)(ULONG_PTR)ib + rf->UnwindData;
        if (!((ui[0] >> 3) & UNW_FLAG_CHAININFO)) { f->p = (BYTE *)(ULONG_PTR)ib + rf->BeginAddress; f->end = (BYTE *)(ULONG_PTR)ib + rf->EndAddress; return 1; }
        rf = (RUNTIME_FUNCTION *)(ui + 4 + ((ui[2] + 1) & ~1) * 2);
    }
    return 0;
}
static BYTE *find_string(const char *s, SIZE_T n, int *hits)   /* n includes the 0 byte */
{
    BYTE *hit = NULL; int i; SIZE_T j;
    for (*hits = 0, i = 0; i < g_nsec; i++) {
        BYTE *b = g_base + g_sec[i].VirtualAddress; SIZE_T len = g_sec[i].Misc.VirtualSize;
        if (g_sec[i].Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE) || !(g_sec[i].Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA) || len <= n) continue;
        for (j = 1; j + n <= len; j++) if (b[j] == (BYTE)s[0] && b[j - 1] == 0 && same(b + j, (const BYTE *)s, n)) { if (!(*hits)++) hit = b + j; }
    }
    return hit;
}
/* the one function that loads the address of a text (lea reg,[rip+x]) */
static int fn_by_string(const char *s, SIZE_T n, struct fn *f)
{
    int hits, refs = 0; SIZE_T i; BYTE *str = find_string(s, n, &hits), *ref = NULL;
    if (hits != 1) { LOG(log_s("text \""); log_s(s); log_s("\": "); log_u((ULONGLONG)hits); log_s(" matches (need 1)")); return 0; }
    for (i = 0; i + 7 <= g_text_len; i++) {
        BYTE *p = g_text + i;
        if ((p[0] & 0xfb) == 0x48 && p[1] == 0x8d && (p[2] & 0xc7) == 0x05 && rel32(p + 3) == str) { if (!refs++) ref = p; }
    }
    if (refs != 1) { LOG(log_s("text \""); log_s(s); log_s("\": used "); log_u((ULONGLONG)refs); log_s(" times in the code (need 1)")); return 0; }
    if (!fn_at(ref, f)) { LOG(log_s("text \""); log_s(s); log_s("\": no function around it")); return 0; }
    return 1;
}
/* does f call a virtual function at byte offset disp of a vtable (call [reg+disp32])? */
static int calls_slot(struct fn *f, DWORD disp)
{
    BYTE *p;
    for (p = f->p; p + 6 <= f->end; p++) if (p[0] == 0xff && (p[1] & 0xf8) == 0x90 && p[1] != 0x94 && same(p + 2, (BYTE *)&disp, 4)) return 1;
    return 0;
}
/* does f load the global g into rcx (mov rcx,[rip+x])? */
static int loads_global(struct fn *f, BYTE *g)
{
    BYTE *p;
    for (p = f->p; p + 7 <= f->end; p++) if (p[0] == 0x48 && p[1] == 0x8b && p[2] == 0x0d && rel32(p + 3) == g) return 1;
    return 0;
}
/* function table of a class, through the type information the compiler leaves in the DLL (first base class, offset 0) */
static void **class_table(const char *name, SIZE_T n)
{
    BYTE *td = NULL, *col = NULL, *b; void **vt = NULL; SIZE_T j, len; int i, step, hits[3] = { 0, 0, 0 };
    for (step = 0; step < 3; step++) {
        for (i = 0; i < g_nsec; i++) {
            if (g_sec[i].Characteristics & IMAGE_SCN_MEM_EXECUTE || !(g_sec[i].Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA)) continue;
            b = g_base + g_sec[i].VirtualAddress; len = g_sec[i].Misc.VirtualSize;
            if (step == 0) { for (j = 16; j + n <= len; j++) if (b[j] == (BYTE)name[0] && b[j + 1] == (BYTE)name[1] && same(b + j, (const BYTE *)name, n)) { td = b + j - 16; hits[0]++; } }
            else if (step == 1) { for (j = 0; j + 24 <= len; j += 4) { DWORD *d = (DWORD *)(b + j); if (d[0] == 1 && d[1] == 0 && d[3] == (DWORD)(td - g_base) && d[5] == (DWORD)(b + j - g_base)) { col = b + j; hits[1]++; } } }
            else for (j = 0; j + 32 <= len; j += 8) if (*(BYTE **)(b + j) == col) { vt = (void **)(b + j + 8); hits[2]++; }
        }
        if (hits[step] != 1) return NULL;
    }
    return vt;
}
#endif
