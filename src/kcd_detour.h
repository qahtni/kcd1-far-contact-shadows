#ifndef KCD_DETOUR_H
#define KCD_DETOUR_H
/* Hook a function of the game while its threads may be running it (shared bug SB-30, ~/docs/kcd1-shared-bugs.md).
 * Needs memcpy, LOG and log_s/log_x. */
#include "kcd_near.h"
#include "kcd_same.h"
/* wait until the loader has finished with the page: execute and not writable, or for 50 ms execute and writable (another plugin of ours was here first and left it so) */
static int page_ready(BYTE *p)
{
    MEMORY_BASIC_INFORMATION mi; int i, open = 0;
    for (i = 0; i < 1000; i++) {
        mi.Protect = 0;
        if (VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT && (mi.Protect == PAGE_EXECUTE_READ || mi.Protect == PAGE_EXECUTE)) return 1;
        open = mi.Protect == PAGE_EXECUTE_READWRITE || mi.Protect == PAGE_EXECUTE_WRITECOPY ? open + 1 : 0; if (open > 50) return 1;
        Sleep(1);
    }
    LOG(log_s("code page protection "); log_x((ULONG_PTR)mi.Protect); log_s(" after 1 s"));
    return 0;
}
static const BYTE JMP_ABS[6] = { 0xff,0x25,0,0,0,0 };   /* jmp [rip+0], the address follows */

/* put a jump to hook at fn; *way = the way to the original (its first len bytes: whole, position independent instructions, + a jump back), set before the game can reach the hook.
 * orig: the len bytes that must be there (at least 8); anything else = another plugin's hook, and nothing is changed.
 * The game's threads may run fn right now: the jump goes in with one 8-byte write, and the bytes after its 5 stay as they were */
static int detour(BYTE *fn, const BYTE *orig, int len, void *hook, void **way)
{
    BYTE *tr, *back = fn + len, jmp[32]; DWORD old; int i, done = 0;
    int reach = 1; if (!page_ready(fn)) return 0;
    if ((tr = alloc_near(fn))) { if (!VirtualProtect(tr, 4096, PAGE_EXECUTE_READWRITE, &old)) return 0; } else { reach = 0; if (len < 14) return 0;   /* the long jump needs 14 bytes */
        if (!(tr = VirtualAlloc(NULL, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) return 0; }
    memcpy(tr, orig, len); memcpy(tr + len, JMP_ABS, 6); memcpy(tr + len + 6, &back, 8);
    memcpy(tr + 64, JMP_ABS, 6); memcpy(tr + 70, &hook, 8);   /* the 5-byte jump lands here */
    FlushInstructionCache(GetCurrentProcess(), tr, 128);
    memcpy(jmp, JMP_ABS, 6); memcpy(jmp + 6, &hook, 8); for (i = 14; i < len; i++) jmp[i] = 0x90;
    if (!VirtualProtect(fn, len, PAGE_EXECUTE_READWRITE, &old)) return 0;   /* and it stays writable: another mod may be about to write to the same page */
    InterlockedExchangePointer(way, tr);
    if (reach) {
        LONG64 was, v; INT32 rel = (INT32)(tr + 64 - (fn + 5)); memcpy(&was, orig, 8); v = was; ((BYTE *)&v)[0] = 0xe9; memcpy((BYTE *)&v + 1, &rel, 4);
        if (InterlockedCompareExchange64((volatile LONG64 *)(void *)fn, v, was) != was) return 0;   /* another plugin was faster */
        FlushInstructionCache(GetCurrentProcess(), fn, len); return 1;
    }
    if (!same(fn, orig, len)) return 0;
    /* another plugin may lock the same page in between: WriteProcessMemory fails then instead of crashing */
    for (i = 0; i < 50 && !(done = WriteProcessMemory(GetCurrentProcess(), fn, jmp, len, NULL)); i++) { Sleep(1); VirtualProtect(fn, len, PAGE_EXECUTE_READWRITE, &old); }
    FlushInstructionCache(GetCurrentProcess(), fn, len);
    return done;
}
/* Put mine into a function table that other plugins change too, *way = what was there. They may lock the page in between: WriteProcessMemory fails then instead of crashing.
 * Written once and never looked at again: another plugin may hook in front of us right away and call us from then on. Old Windows versions keep Direct3D's tables between
 * code, so the page stays executable there. */
static int table_hook(void **slot, void *mine, void **way)
{
    MEMORY_BASIC_INFORMATION mi; DWORD old, rw = VirtualQuery(slot, &mi, sizeof mi) && mi.Protect & 0xf0 ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE; int i, done = 0;
    for (i = 0; i < 50 && !done; i++) { VirtualProtect(slot, 8, rw, &old); *(void *volatile *)way = *(void *volatile *)slot; if (!(done = WriteProcessMemory(GetCurrentProcess(), slot, &mine, 8, NULL))) Sleep(1); }
    return done;
}
#endif
