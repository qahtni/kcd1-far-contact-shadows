#ifndef KCD_READABLE_H
#define KCD_READABLE_H
/* 1 = all n bytes at q may be read, across region borders. (DLSS has its own version, with a cache and Mac memory.) */
static int readable(const void *q, SIZE_T n)
{
    MEMORY_BASIC_INFORMATION mbi; const BYTE *p = q, *end = p + n;
    if (!p) return 0;
    while (p < end) {
        if (!VirtualQuery(p, &mbi, sizeof mbi)) return 0;
        if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD))) return 0;
        p = (const BYTE *)mbi.BaseAddress + mbi.RegionSize;
    }
    return 1;
}
#endif
