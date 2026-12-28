/* KCDFarContactShadows 2.1 - plugin (ASI) for Kingdom Come: Deliverance (KCD1), any store version.
 *
 * The mod's sun shadow shader is the file Shaders/HWScripts/CryFX/ShadowMaskGen.cfx in Mods/.../FarContactShadows.pak. The game
 * compiles shader source only when it has no compiled version, and Engine/shadercache.pak holds compiled stock versions of the two
 * sun shadow shaders. Releases 1.0-1.0.2 replaced that pak with a copy without the two files. This plugin leaves it alone: it makes
 * the game's own "open a shader cache file" function (CResFile::mrOpen) fail for exactly those two files, in memory. The game then
 * does what it does for any missing file: it compiles the source once and keeps the result in the user shader cache.
 *
 * The game asks for the files twice. First, at start, it loads every shader of the pak in advance; the mods are not loaded yet at that
 * point, and a stock shader loaded there would be used for good. There the two files are always refused, which costs nothing: it is
 * only a warm-up. Later it opens the file of each shader it needs. There they are refused only while the mod's shader source is what
 * the game would compile (checked through the game's own file system). Without the mod's pak the stock shaders load at that point, so
 * the sun shadows cannot go missing.
 *
 * Since 2.0 the contact shadows themselves are drawn by the plugin with Bend Studio's method (src/bend): after the game's last sun shadow
 * pass it runs their compute shader on the game's depth picture and puts the result into the game's sun shadow mask. If that is not
 * possible, the shader's own ray does the job, as in 1.2.0.
 *
 * Since 2.1 there are also contact shadows for torches, candles and other local lights (lights_run.h, off unless LightShadows = 1 in the
 * settings file when the game starts).
 *
 * Since 1.2.0 it also passes the settings (KCDFarContactShadows.ini, and the "Contact Shadows" row it adds to the graphics settings)
 * to the shader while the game runs: before each sun shadow pass it writes two constant vectors of the renderer that this pass does
 * not use, and puts the old values back afterwards. If one of these parts is not found in the game's code, the shadows still work
 * with their default settings, and the log says what is missing.
 *
 * No fixed addresses. mrOpen is found by the error text only it uses ("Open - No Resource name"): the text in the data, the one
 * instruction that loads its address, and the function around it from the exception table. The advance loader is found the same way
 * ("ShaderCache rejected (damaged?) file ..."). The file system pointer and the numbers of
 * its functions are read from, or checked against, the code of mrOpen and its helpers. If anything does not fit, nothing is changed
 * and the log says why. Log: KCDFarContactShadows.log next to the .asi.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>

#define TITLE "KCDFarContactShadows 2.1"
#define MARKER "FarContactShadows (kcd1-sss)"   /* comment in the mod's ShadowMaskGen.cfx */
#define SOURCE "Shaders/HWScripts/CryFX/ShadowMaskGen.cfx"

void *memcpy(void *d, const void *s, size_t n) { BYTE *a = d; const BYTE *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { BYTE *a = d; while (n--) *a++ = (BYTE)c; return d; }
static int same(const BYTE *a, const BYTE *b, SIZE_T n) { while (n--) if (*a++ != *b++) return 0; return 1; }

/* ---- log ---- */
static WCHAR g_log_path[MAX_PATH + 32], g_ini_path[MAX_PATH + 32]; static CRITICAL_SECTION g_log_cs; static DWORD g_t0;
static int g_log_open; static char g_line[600]; static DWORD g_len;
static void log_s(const char *s) { while (*s && g_len < sizeof g_line - 2) g_line[g_len++] = *s++; }
static void log_u(ULONGLONG v) { char t[24]; int i = 0; do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v); while (i && g_len < sizeof g_line - 2) g_line[g_len++] = t[--i]; }
static void log_x(ULONG_PTR v) { char t[16]; int i = 0; do { t[i++] = "0123456789abcdef"[v & 15]; v >>= 4; } while (v); log_s("0x"); while (i && g_len < sizeof g_line - 2) g_line[g_len++] = t[--i]; }
static void log_begin(void) { EnterCriticalSection(&g_log_cs); g_len = 0; log_u(GetTickCount() - g_t0); log_s(" ms: "); }
static void log_end(void)
{
    HANDLE h; DWORD w;
    g_line[g_len++] = '\r'; g_line[g_len++] = '\n';
    h = CreateFileW(g_log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, g_log_open ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { g_log_open = 1; SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, g_line, g_len, &w, NULL); CloseHandle(h); }
    LeaveCriticalSection(&g_log_cs);
}
#define LOG(...) do { log_begin(); __VA_ARGS__; log_end(); } while (0)
static void paths_init(HINSTANCE self)
{
    static const WCHAR name[] = L"KCDFarContactShadows.log";
    DWORD n = GetModuleFileNameW(self, g_log_path, MAX_PATH), i;
    while (n && g_log_path[n - 1] != L'\\' && g_log_path[n - 1] != L'/') n--;
    for (i = 0; name[i]; i++) g_log_path[n + i] = g_ini_path[n + i] = name[i];
    for (i = 0; i < n; i++) g_ini_path[i] = g_log_path[i];
    g_log_path[n + sizeof name / 2 - 1] = 0;
    memcpy(g_ini_path + n + sizeof name / 2 - 1 - 3, L"ini", 8);
}

/* ---- finding the code ---- */
static BYTE *g_base, *g_text; static SIZE_T g_text_len;
static IMAGE_SECTION_HEADER *g_sec; static int g_nsec;
struct fn { BYTE *p, *end; };
static BYTE *rel32(BYTE *at) { INT32 r; memcpy(&r, at, 4); return at + 4 + r; }
static int in_text(const BYTE *p) { return p >= g_text && p < g_text + g_text_len; }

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

/* ---- the game's file system (ICryPak), as numbered in game version 1.9 ---- */
#define PAK_FOPEN  0x128   /* FILE *FOpen(name, mode, flags) */
#define PAK_FREAD  0x138   /* size_t FReadRaw(buf, size, count, FILE *) */
#define PAK_FCLOSE 0x1c0   /* int FClose(FILE *) */
typedef void *(*fopen_t)(void *, const char *, const char *, unsigned);
typedef SIZE_T (*fread_t)(void *, void *, SIZE_T, SIZE_T, void *);
typedef int (*fclose_t)(void *, void *);
static void **g_pak;       /* -> gEnv->pCryPak */
#define PAK_FN(pak, off, type) ((type)*(void **)(*(BYTE **)(pak) + (off)))

/* is the mod's shader source the one the game would compile? 1 = yes */
static int g_mod_seen;
static int mod_source_loaded(void)
{
    static LONG warned; void *pak = *g_pak, *f; BYTE *buf; SIZE_T n = 0, i, cap = 1 << 20; int found = 0;
    if (g_mod_seen) return 1;
    if (pak && (f = PAK_FN(pak, PAK_FOPEN, fopen_t)(pak, SOURCE, "rb", 0))) {
        if ((buf = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) {
            /* one byte short of the buffer; a short read returns the bytes there are */
            n = PAK_FN(pak, PAK_FREAD, fread_t)(pak, buf, 1, cap - 1, f);
            for (i = 0; n < cap && i + sizeof MARKER - 1 <= n; i++) if (buf[i] == MARKER[0] && same(buf + i, (const BYTE *)MARKER, sizeof MARKER - 1)) { found = 1; break; }
            VirtualFree(buf, 0, MEM_RELEASE);
        }
        PAK_FN(pak, PAK_FCLOSE, fclose_t)(pak, f);
    }
    if (found) { g_mod_seen = 1; LOG(log_s("the mod's shader source is loaded ("); log_u(n); log_s(" bytes)")); }
    else if (!InterlockedExchange(&warned, 1)) LOG(log_s("the mod's shader source is NOT loaded ("); log_u(n); log_s(" bytes read): normal sun shadows. Is Mods\\FarContactShadows there, and listed in Mods\\mod_order.txt if that file exists?"));
    return found;
}

/* ---- the hook ---- */
typedef int (*mropen_t)(void *rf, unsigned access, void *lookup, void *dir);
static mropen_t g_mropen;
static struct fn g_preload;   /* the function that loads the shaders of the pak in advance */
static int from_preload(BYTE *ret) { struct fn f; return (ret >= g_preload.p && ret < g_preload.end) || (fn_at(ret, &f) && f.p == g_preload.p); }
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c == '\\' ? '/' : c; }
/* Shaders/Cache/<api>/cg?shaders/ShadowMaskGen@DeferredShadow?S.fxcb in the game's own cache (user cache paths start with %USER%) */
static int is_stock_sun_shadow(const char *n)
{
    static const char pre[] = "shaders/cache/", ps[] = "/shadowmaskgen@deferredshadowps.fxcb", vs[] = "/shadowmaskgen@deferredshadowvs.fxcb";
    int i, len, d, a = 1, b = 1;
    for (i = 0; pre[i]; i++) if (lower(n[i]) != pre[i]) return 0;
    for (len = i; n[len] && len < 1024; len++) ;
    if ((d = len - (int)(sizeof ps - 1)) < i - 1) return 0;
    for (i = 0; ps[i]; i++) { int c = lower(n[d + i]); if (c != ps[i]) a = 0; if (c != vs[i]) b = 0; }
    return a || b;
}
static __attribute__((noinline)) int hook_mropen(void *rf, unsigned access, void *lookup, void *dir)
{
    static LONG count[2]; const char *name = rf ? *(const char **)rf : NULL;
    if (name && is_stock_sun_shadow(name)) {
        int pre = from_preload(__builtin_return_address(0));
        if (pre || mod_source_loaded()) {
            if (InterlockedIncrement(&count[pre]) <= 4) LOG(log_s(pre ? "left out of the advance loading: " : "stock shader refused: "); log_s(name));
            return 0;   /* = "cannot open the file" */
        }
    }
    return g_mropen(rf, access, lookup, dir);
}

/* wait until the loader has finished with the page (execute, not writable), so the protection restored below is the final one */
static int page_ready(BYTE *p)
{
    MEMORY_BASIC_INFORMATION mi; int i;
    for (i = 0; i < 1000; i++) {
        mi.Protect = 0;
        if (VirtualQuery(p, &mi, sizeof mi) && mi.State == MEM_COMMIT && (mi.Protect == PAGE_EXECUTE_READ || mi.Protect == PAGE_EXECUTE)) return 1;
        Sleep(1);
    }
    LOG(log_s("code page protection "); log_x((ULONG_PTR)mi.Protect); log_s(" after 1 s"));
    return 0;
}
/* mrOpen's first instructions: mov [rsp+10h],rbx ; mov [rsp+18h],rsi ; push rbp ; push rdi ; push r12 (14 bytes, position independent) */
static const BYTE PROLOGUE[14] = { 0x48,0x89,0x5c,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x55, 0x57, 0x41,0x54 };
static const BYTE JMP_ABS[6] = { 0xff,0x25,0,0,0,0 };   /* jmp [rip+0], the address follows */

/* put a jump to hook at fn; *way = the way to the original (its first len bytes: whole, position independent instructions, + a jump back), set before the game can reach the hook */
static int detour(BYTE *fn, int len, void *hook, void **way)
{
    BYTE *tr, *back = fn + len, jmp[32]; DWORD old, tmp; int i;
    if (!page_ready(fn) || !(tr = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) return 0;
    memcpy(tr, fn, len); memcpy(tr + len, JMP_ABS, 6); memcpy(tr + len + 6, &back, 8);
    FlushInstructionCache(GetCurrentProcess(), tr, 64);
    memcpy(jmp, JMP_ABS, 6); memcpy(jmp + 6, &hook, 8); for (i = 14; i < len; i++) jmp[i] = 0x90;
    if (!VirtualProtect(fn, len, PAGE_EXECUTE_READWRITE, &old)) return 0;
    InterlockedExchangePointer(way, tr); memcpy(fn, jmp, len);
    VirtualProtect(fn, len, old, &tmp); FlushInstructionCache(GetCurrentProcess(), fn, len);
    return 1;
}
static int resolve(struct fn *mr)
{
    static const char anchor[] = "Open - No Resource name", anchor2[] = "ShaderCache rejected (damaged?) file %s: %s"; BYTE *p, *g = NULL; int n = 0, other = 0, opener = 0, closer = 0, i; struct fn f, c;
    if (!fn_by_string(anchor, sizeof anchor, mr) || !fn_by_string(anchor2, sizeof anchor2, &g_preload)) return 0;
    if (!same(mr->p, PROLOGUE, sizeof PROLOGUE)) { LOG(log_s("mrOpen at WHGame.dll+"); log_x((ULONG_PTR)(mr->p - g_base)); log_s(": different first bytes (another plugin's hook, or another build)")); return 0; }
    for (p = g_preload.p, i = 0; p + 5 <= g_preload.end; p++) if (*p == 0xe8 && rel32(p + 1) == mr->p) i++;
    if (!i) { LOG(log_s("the advance loader does not call mrOpen")); return 0; }
    for (p = mr->p; p + 7 <= mr->end; p++) if (p[0] == 0x48 && p[1] == 0x8b && p[2] == 0x0d) { BYTE *t = rel32(p + 3); if (!g) g = t; if (t == g) n++; else other++; }
    if (n < 2 || other) { LOG(log_s("file system pointer: "); log_u((ULONGLONG)n); log_s(" uses, "); log_u((ULONGLONG)other); log_s(" others")); return 0; }
    if (!calls_slot(mr, PAK_FREAD)) { LOG(log_s("file system: read function not where expected")); return 0; }
    /* mrOpen calls the helper that opens the file, and that one calls the helper that closes it */
    for (p = mr->p; p + 5 <= mr->end && !opener; p++) {
        if (*p != 0xe8 || !in_text(rel32(p + 1)) || !fn_at(rel32(p + 1), &f) || f.p != rel32(p + 1) || !loads_global(&f, g) || !calls_slot(&f, PAK_FOPEN)) continue;
        opener = 1;
        for (p = f.p; p + 5 <= f.end && !closer; p++)
            if (*p == 0xe8 && in_text(rel32(p + 1)) && fn_at(rel32(p + 1), &c) && c.p == rel32(p + 1) && loads_global(&c, g) && calls_slot(&c, PAK_FCLOSE)) closer = 1;
        break;
    }
    if (!opener || !closer) { LOG(log_s("file system: "), log_s(opener ? "close" : "open"), log_s(" function not where expected")); return 0; }
    g_pak = (void **)g;
    return 1;
}
/* ---- settings ---- */
#define LIGHT_TEXT "; Experimental: contact shadows for torches, candles and other lights, also those without shadows of their own. 0 = off, 1 = on (after changing it to 1, start the game again).\r\nLightShadows = 0\r\n"
static const char INI_TEXT[] =
    "; Far Contact Shadows settings. Changes in this file work at once, also while the game runs.\r\n\r\n"
    "; Off (the game's own contact shadows, about 3 m), Performance (shorter shadows, cheaper) or Quality (longer shadows).\r\n"
    "; The Contact Shadows row in the game's graphics settings writes this line.\r\n"
    "Quality = Quality\r\n\r\n"
    "; How dark the shadows are, 0 to 1.\r\nStrength = 1.0\r\n\r\n"
    "; How thick objects count as, 0.25 to 4. Higher closes gaps in shadows, too high adds false shadows behind thin objects.\r\nThickness = 1.0\r\n\r\n"
    LIGHT_TEXT;
enum { S_STR, S_THICK, S_LIGHTS, S_LSTR, S_LLEN, S_LTHICK, S_LDIST, S_LPIX, S_LSTEPS, S_LKINDS, S_LFREE, S_LBIAS, S_LSOFT, S_LSCAT, S_N };
static const struct { const char *key; float lo, hi, def; } SET[S_N] = { { "strength", 0, 1, 1 }, { "thickness", 0.25f, 4, 1 }, { "lightshadows", 0, 1, 0 }, { "lightstrength", 0, 1, 1 }, { "lightlength", 0.01f, 5, 0.5f }, { "lightthickness", 0.05f, 10, 1 }, { "lightdistance", 1, 200, 30 }, { "lightpixels", 0.01f, 1, 0.12f },
    { "lightsteps", 4, 128, 32 }, { "lightkinds", 0, 7, 3 }, { "lightfree", 0, 2, 0.12f }, { "lightbias", 0, 20, 1 }, { "lightsoft", 0.5f, 10, 1 }, { "lightscatter", 0, 1, 1 } };
static const char *const MODES[] = { "Off", "Performance", "Quality" };
#define MODE_N 3
static float g_set[S_N]; static volatile int g_mode = 2;
static FILETIME g_ini_time; static char g_ini[8192]; static DWORD g_ini_len;
static void log_f(float v) { ULONGLONG m = (ULONGLONG)(v * 1000.0f + 0.5f); log_u(m / 1000); log_s("."); m %= 1000; if (m < 100) log_s("0"); if (m < 10) log_s("0"); log_u(m); }
static int key_is(const char *p, const char *key) { while (*key) if (lower(*p++) != *key++) return 0; while (*p == ' ' || *p == '\t') p++; return *p == '='; }
static float number(const char *p) { float v = 0, f = 0.1f; int neg = *p == '-'; if (neg) p++; while (*p >= '0' && *p <= '9') v = v * 10 + (float)(*p++ - '0'); if (*p == '.' || *p == ',') for (p++; *p >= '0' && *p <= '9'; p++, f *= 0.1f) v += f * (float)(*p - '0'); return neg ? -v : v; }
static int g_ini_big;   /* the file is longer than the buffer: read what fits, never write it back */
static int ini_read(void)   /* 1 = read, 0 = there is no file, -1 = another program holds it at the moment */
{
    HANDLE h = CreateFileW(g_ini_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    if (!ReadFile(h, g_ini, sizeof g_ini - 1, &n, NULL)) { CloseHandle(h); return -1; }
    g_ini_big = GetFileSize(h, NULL) > n; GetFileTime(h, NULL, NULL, &g_ini_time); CloseHandle(h); g_ini_len = n; g_ini[n] = 0;
    return 1;
}
static void ini_write(const char *a, DWORD an, const char *b, DWORD bn, const char *c, DWORD cn)
{
    DWORD w; HANDLE h = CreateFileW(g_ini_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { LOG(log_s("KCDFarContactShadows.ini is not writable: the setting is not saved")); return; }
    WriteFile(h, a, an, &w, NULL); if (bn) WriteFile(h, b, bn, &w, NULL); if (cn) WriteFile(h, c, cn, &w, NULL);
    GetFileTime(h, NULL, NULL, &g_ini_time); CloseHandle(h);
}
/* add text at the end of the file, on a line of its own */
static void ini_add(const char *t, DWORD n)
{
    if (g_ini_big) { LOG(log_s("KCDFarContactShadows.ini is too long: the setting is not saved")); return; }
    if (g_ini_len && g_ini[g_ini_len - 1] != '\n') ini_write(g_ini, g_ini_len, "\r\n", 2, t, n); else ini_write(g_ini, g_ini_len, t, n, NULL, 0);
}
static int settings_load(void)   /* 0 = the file could not be read: the settings stay as they are, watch() tries again */
{
    const char *p; int i, mode = 2, k, r = ini_read(), light = 0; float v[S_N];
    if (r < 0) return 0;
    if (!r) { ini_write(INI_TEXT, sizeof INI_TEXT - 1, NULL, 0, NULL, 0); if (ini_read() < 1) { g_ini[0] = 0; light = 1; } }
    for (i = 0; i < S_N; i++) v[i] = SET[i].def;
    p = g_ini; if ((BYTE)p[0] == 0xef && (BYTE)p[1] == 0xbb && (BYTE)p[2] == 0xbf) p += 3;   /* UTF-8 mark */
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        for (i = 0; i < S_N; i++) if (key_is(p, SET[i].key)) { const char *q = p; float x; while (*q != '=') q++; q++; while (*q == ' ' || *q == '\t') q++; x = number(q); v[i] = x < SET[i].lo ? SET[i].lo : x > SET[i].hi ? SET[i].hi : x; if (i == S_LIGHTS) light = 1; }
        if (key_is(p, "quality")) { const char *q = p; while (*q != '=') q++; q++; while (*q == ' ' || *q == '\t') q++; for (i = 0; i < MODE_N; i++) { for (k = 0; MODES[i][k] && lower(q[k]) == lower(MODES[i][k]); k++) ; if (!MODES[i][k]) mode = i; } }
        while (*p && *p != '\n') p++;
    }
    memcpy(g_set, v, sizeof v); g_mode = mode;
    LOG(log_s("settings: "); log_s(MODES[mode]); for (i = 0; i < S_N; i++) { log_s(", "); log_s(SET[i].key); log_s(" "); log_f(g_set[i]); });
    if (!light) { static int once; if (!once++) ini_add("\r\n" LIGHT_TEXT, sizeof LIGHT_TEXT + 1); }   /* a file from an older version: add the new switch */
    return 1;
}
static void save_mode(int mode)   /* rewrite the Quality line, keep the rest of the file */
{
    DWORD i = 0, e, n = 0; const char *t = MODES[mode]; char line[40]; const char *k = "Quality = "; int j;
    for (j = 0; k[j]; j++) line[n++] = k[j];
    for (j = 0; t[j]; j++) line[n++] = t[j];
    line[n++] = '\r'; line[n++] = '\n';
    if ((j = ini_read()) == 0) { ini_write(INI_TEXT, sizeof INI_TEXT - 1, NULL, 0, NULL, 0); j = ini_read(); }
    if (j < 1 || g_ini_big) { LOG(log_s(j < 1 ? "KCDFarContactShadows.ini cannot be read: the setting is not saved" : "KCDFarContactShadows.ini is too long: the setting is not saved")); return; }
    while (i < g_ini_len) {
        DWORD b = i; while (g_ini[b] == ' ' || g_ini[b] == '\t') b++;
        for (e = i; e < g_ini_len && g_ini[e] != '\n'; e++) ;
        if (e < g_ini_len) e++;
        if (key_is(g_ini + b, "quality")) { ini_write(g_ini, i, line, n, g_ini + e, g_ini_len - e); return; }
        i = e;
    }
    ini_add(line, n);
}

/* ---- the sun shadow pass: one call per cascade ---- */
typedef void (*pass_t)(BYTE *renderer, void *light, BYTE *frustum, ULONG_PTR shadow, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7);
static pass_t g_pass; static DWORD g_slots; static void *g_cv_ss;   /* r_ShadowsScreenSpace: 0 at the Low shadow setting */
#define SLOT_A 7
#define SLOT_B 8
#define VT(p, i) ((*(void ***)(p))[i])
typedef int (*getival_t)(void *);
#define CVAR_INT(cv) (((getival_t)VT(cv, 2))(cv))
/* mov rax,rsp ; mov [rax+20h],r9b ; mov [rax+10h],rdx ; push rbp ; push rbx ; push rsi */
static const BYTE PASS_PROLOGUE[14] = { 0x48,0x8b,0xc4, 0x44,0x88,0x48,0x20, 0x48,0x89,0x50,0x10, 0x55, 0x53, 0x56 };
/* ---- Bend Studio's shadows, drawn by the plugin ---- */
static ID3D11DeviceContext *g_ctx; static ID3D11Device *g_dev;
static void find_device(BYTE *rd)
{
    static const GUID iid = { 0xdb6f6ddb, 0xac77, 0x4e88, { 0x82,0x53,0x81,0x9d,0xf9,0xbb,0xf1,0x40 } }; BYTE *m = (BYTE *)GetModuleHandleA("d3d11.dll"); DWORD sz, o;
    if (!m) return;
    sz = ((IMAGE_NT_HEADERS *)(m + ((IMAGE_DOS_HEADER *)m)->e_lfanew))->OptionalHeader.SizeOfImage;
    for (o = 8; o < 0x40000 && !g_ctx; o += 8) {
        BYTE **q; if (!(o & 4095) && IsBadReadPtr(rd + o, 4096)) break;
        q = *(BYTE ***)(rd + o); if ((ULONG_PTR)q < 0x10000 || ((ULONG_PTR)q & 7) || (ULONG_PTR)q >> 47 || IsBadReadPtr(q, 8)) continue;
        if (*q < m || *q >= m + sz) continue;
        if (((IUnknown *)q)->lpVtbl->QueryInterface((IUnknown *)q, &iid, (void **)&g_dev) == 0 && g_dev) { ID3D11Device_GetImmediateContext(g_dev, &g_ctx); LOG(log_s("graphics device found at renderer+"); log_x(o)); }
    }
}
#include "bend/bend_run.h"

/* The engine draws the sun shadows cascade by cascade, near to far, each limited by the stencil to the pixels it covers. The shader gets two vectors:
 * A = 7312 + mode + 16 * kind, length, strength, thickness; B = the cascade's edge fade (the game writes it itself), foliage, soft end, edge fade.
 * Normally strength is 0: no ray in the shader, and after the last cascade Bend's shadows for the whole screen.
 * Without Bend's part: the shader's ray in every cascade, and in Quality once more without a stencil limit (kind 1) for everything past the last cascade. */
#define FR_TYPE(f) (*(int *)(f))
#define FR_BLEND(f) (*((f) + 0xaa))
#define FR_LOD(f) (*(int *)((f) + 0x1074))
static __attribute__((noinline)) void hook_pass(BYTE *rd, void *light, BYTE *frustum, ULONG_PTR shadow, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7)
{
    static int seen, last; float *a = (float *)(rd + g_slots) + SLOT_A * 4, *b = (float *)(rd + g_slots) + SLOT_B * 4, keep[8];
    int i, mode = g_mode, bend, lod = FR_LOD(frustum), sun = (shadow & 255) && !(a5 & 255) && !(a6 & 255) && (unsigned)FR_TYPE(frustum) <= 2, end;
    if (g_cv_ss && CVAR_INT(g_cv_ss) == 0) mode = 0;
    bend = mode && bend_ready(rd);
    for (i = 0; i < 4; i++) { keep[i] = a[i]; keep[i + 4] = b[i]; }
    a[0] = 7312.0f + (float)(bend ? 2 : mode); a[1] = 1; a[2] = bend ? 0 : g_set[S_STR]; a[3] = g_set[S_THICK]; b[0] = b[2] = 0.5f; b[1] = 1; b[3] = 0.05f;
    if (sun) { if (lod < seen) { last = seen; seen = 0; } if (lod > seen) seen = lod; }
    g_pass(rd, light, frustum, shadow, a5, a6, a7);
    end = sun && last >= 1 && lod == last;
    if (end && bend) bend_frame(mode == 2);
    else if (end && mode == 2 && FR_BLEND(frustum)) { a[0] = 7312.0f + 2 + 16; g_pass(rd, light, frustum, shadow, 0, 0, 0); }
    for (i = 0; i < 4; i++) { a[i] = keep[i]; b[i] = keep[i + 4]; }
}
/* offset of the renderer's constant vectors: the caller of the pass stores x, y, z of vectors 10, 11 and 12 (movss [reg+disp32],xmm) */
static int slots_from(struct fn *f, DWORD *out)
{
    DWORD d[64]; int n = 0, i, k, j, hit = 0; BYTE *p;
    for (p = f->p; p + 8 <= f->end; p++) if (p[0] == 0xf3 && p[1] == 0x0f && p[2] == 0x11 && (p[3] & 0xc0) == 0x80 && (p[3] & 7) != 4 && n < 64) { memcpy(&d[n++], p + 4, 4); p += 7; }
    for (i = 0; i < n; i++) {
        for (k = 0; k < 9; k++) { DWORD want = d[i] + (DWORD)(k / 3) * 16 + (DWORD)(k % 3) * 4; for (j = 0; j < n && d[j] != want; j++) ; if (j == n) break; }
        if (k == 9 && d[i] >= 160 && (!hit || *out != d[i] - 160)) { *out = d[i] - 160; hit++; }
    }
    return hit == 1;
}
static void pass_install(void)
{
    static const char name[] = "DeferredShadowPass"; int hits, fit = 0, callers = 0; SIZE_T i; struct fn f, pass = { NULL, NULL }; BYTE *str = find_string(name, sizeof name, &hits), *last = NULL; DWORD v = 0;
    /* several functions use the name; the pass is the one with these first bytes */
    for (i = 0; hits == 1 && i + 7 <= g_text_len; i++) {
        BYTE *p = g_text + i;
        if ((p[0] & 0xfb) == 0x48 && p[1] == 0x8d && (p[2] & 0xc7) == 0x05 && rel32(p + 3) == str && fn_at(p, &f) && same(f.p, PASS_PROLOGUE, sizeof PASS_PROLOGUE) && f.p != pass.p) { pass = f; fit++; }
    }
    for (i = 0; fit == 1 && i + 5 <= g_text_len; i++) {
        if (g_text[i] != 0xe8 || rel32(g_text + i + 1) != pass.p || !fn_at(g_text + i, &f) || f.p == last) continue;
        last = f.p; if (slots_from(&f, &v)) { if (!callers || v != g_slots) callers++; g_slots = v; }
    }
    if (fit != 1 || callers != 1) { LOG(log_s("sun shadow pass not recognised ("); log_u((ULONGLONG)fit); log_s(", "); log_u((ULONGLONG)callers); log_s("): the shadows work with their default settings")); g_slots = 0; return; }
    if (!detour(pass.p, sizeof PASS_PROLOGUE, (void *)hook_pass, (void **)&g_pass)) { LOG(log_s("sun shadow pass: cannot install, default settings")); return; }
    LOG(log_s("live settings: sun shadow pass at +"); log_x((ULONG_PTR)(pass.p - g_base)); log_s(", constants at renderer+"); log_x(g_slots));
}

/* ---- the row in the graphics settings ---- */
/* The page MM_AdvancedGraphics.xml is a flow graph. The game parses it once, when the menus load; the row is added to the text in memory.
 * Both ways into the parser are hooked: LoadXmlFromFile for the game's own load, LoadXmlFromBuffer because my DLSS mod loads the page
 * itself (with its own rows added) and hands it over as text. The hooks sit in the function table of the class behind the system object's
 * two functions (CXmlUtils), and the code of those two is only read: the DLSS mod compares it to find them, in whatever order both start. */
#define CVAR "r_FarContactShadows"
#define ROW_ANCHOR "nodeIn=\"601\" nodeOut=\"813\""   /* last choice of Shadows -> next row */
static const char ROW_NODES[] =
    "    <Node Id=\"1100\" Class=\"UI:Functions:MainMenu:AddChoicesButton\" pos=\"-740,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Contact Shadows\" tooltip=\"Far Contact Shadows. Off: the game's own, about 3 m. Performance: shorter shadows. Quality: longer shadows.\" disable=\"0\" sound=\"\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1101\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-440,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"0\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Off\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1102\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-290,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"1\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Performance\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1103\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-140,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"2\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Quality\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1104\" Class=\"Debug:ConsoleVariable\" pos=\"1510,1400,0\" flags=\"0\">\r\n      <Inputs CVar=\"" CVAR "\" Value=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1105\" Class=\"UI:Functions:MainMenu:SetChoice\" pos=\"1990,1400,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" id=\"SW_FCS\" containerIndex=\"0\" choiceId=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1106\" Class=\"UI:Functions:MainMenu:GetChoice\" pos=\"760,5800,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" id=\"SW_FCS\" containerIndex=\"0\" />\r\n    </Node>\r\n";
#define EDGE(in, out, pin, pout) "    <Edge nodeIn=\"" in "\" nodeOut=\"" out "\" portIn=\"" pin "\" portOut=\"" pout "\" enabled=\"1\" />\r\n"
static const char ROW_CHAIN[] = EDGE("1100", "813", "Call", "OnCall") EDGE("1101", "1100", "Call", "OnCall") EDGE("1102", "1101", "Call", "OnCall") EDGE("1103", "1102", "Call", "OnCall") EDGE("601", "1103", "Call", "OnCall");
static const char ROW_EDGES[] =   /* 146: the page opens; 732: undo; 785: apply (the wiring of the page's other rows) */
    EDGE("1104", "146", "Get", "OnCall") EDGE("1105", "1104", "Call", "CurValue") EDGE("1105", "1104", "choiceId", "CurValue") EDGE("1104", "732", "Set", "onEvent")
    EDGE("1106", "785", "Call", "out") EDGE("1104", "1106", "Set", "OnCall") EDGE("1104", "1106", "Value", "ReturnVal");
typedef void *(*xmlfile_t)(void *xu, void **ret, const char *file, ULONG_PTR reuse, ULONG_PTR a5);
typedef void *(*xmlbuf_t)(void *xu, void **ret, const char *buf, SIZE_T size, ULONG_PTR reuse);
static xmlfile_t g_xmlfile; static xmlbuf_t g_xmlbuf; static void *g_cv; static int g_cv_last;
static const char *find(const char *h, SIZE_T n, const char *s, SIZE_T len) { SIZE_T i; for (i = 0; i + len <= n; i++) if (h[i] == s[0] && same((const BYTE *)h + i, (const BYTE *)s, len)) return h + i; return NULL; }
#define FIND(h, n, s) find(h, n, s, sizeof(s) - 1)
static const char *line_start(const char *b, const char *p) { while (p > b && p[-1] != '\n') p--; return p; }
/* the page with the row, or NULL. The buffer stays: the parser may keep pointers into it */
static char *add_row(const char *src, SIZE_T n, SIZE_T *out)
{
    const char *nodes = FIND(src, n, "</Nodes>"), *edges = FIND(src, n, "</Edges>"), *e = FIND(src, n, ROW_ANCHOR), *e2; char *d, *w; SIZE_T cap = n + sizeof ROW_NODES + sizeof ROW_CHAIN + sizeof ROW_EDGES;
    if (!nodes || !edges || !e || !(nodes < e && e < edges) || !FIND(src, n, "Node Id=\"146\"") || !FIND(src, n, "Node Id=\"732\"") || !FIND(src, n, "Node Id=\"785\"") || FIND(src, n, "Node Id=\"1100\"")) return NULL;
    nodes = line_start(src, nodes); edges = line_start(src, edges); e = line_start(src, e);
    for (e2 = e; *e2 != '\n'; e2++) ;
    e2++;
    if (!(d = w = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return NULL;
#define PUT(p, len) (memcpy(w, p, len), w += (len))
    PUT(src, nodes - src); PUT(ROW_NODES, sizeof ROW_NODES - 1); PUT(nodes, e - nodes); PUT(ROW_CHAIN, sizeof ROW_CHAIN - 1); PUT(e2, edges - e2); PUT(ROW_EDGES, sizeof ROW_EDGES - 1); PUT(edges, src + n - edges);
    *w = 0; *out = (SIZE_T)(w - d);
    return d;
}
/* the game's console: gEnv->pConsole lies 0x58 after gEnv->pCryPak; proven by asking it for a variable that must exist */
typedef void *(*getcvar_t)(void *, const char *); typedef void *(*regint_t)(void *, const char *, int, int, const char *, void *); typedef void (*forceset_t)(void *, const char *);
static int in_image(const void *p) { const BYTE *b = p; return b > g_base && b < g_base + ((IMAGE_NT_HEADERS64 *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew))->OptionalHeader.SizeOfImage; }
static void *console(void) { void *c = *(void **)((BYTE *)g_pak + 0x58); return c && in_image(*(void **)c) && in_text(VT(c, 3)) && in_text(VT(c, 23)) ? c : NULL; }
static void cvar_setup(void)   /* on the game's main thread, right before the menu page loads */
{
    void *c = console();
    if (!c) { LOG(log_s("console not found: no menu row")); return; }
    g_cv_ss = ((getcvar_t)VT(c, 23))(c, "r_ShadowsScreenSpace");
    if (!g_cv_ss) { LOG(log_s("console: r_ShadowsScreenSpace is missing")); return; }
    if (!(g_cv = ((getcvar_t)VT(c, 23))(c, CVAR)))
        g_cv = ((regint_t)VT(c, 3))(c, CVAR, g_mode > 2 ? 2 : g_mode, 0, "Far Contact Shadows mod: 0 Off (the game's own contact shadows), 1 Performance, 2 Quality", NULL);
    if (g_cv) g_cv_last = CVAR_INT(g_cv);
}
static void page_log(int ok, const char *how) { LOG(log_s("graphics settings: "); log_s(ok ? "Contact Shadows row added (" : "row NOT added ("); log_s(how); log_s(ok ? ")" : "): choose the quality in KCDFarContactShadows.ini")); }
static __attribute__((noinline)) void *hook_xmlbuf(void *xu, void **ret, const char *buf, SIZE_T size, ULONG_PTR reuse)
{
    if (buf && size > 20000 && size < (4u << 20) && buf[0] == '<' && FIND(buf, size, ROW_ANCHOR) && FIND(buf, size, "SW_SHD")) {
        SIZE_T n; char *d; void *r;
        if (!g_cv) cvar_setup();
        if (g_cv && (d = add_row(buf, size, &n))) { r = g_xmlbuf(xu, ret, d, n, reuse); if (r && *ret) { page_log(1, "together with another mod's rows"); return r; } }
        page_log(0, "page from another mod");
    }
    return g_xmlbuf(xu, ret, buf, size, reuse);
}
static __attribute__((noinline)) void *hook_xmlfile(void *xu, void **ret, const char *file, ULONG_PTR reuse, ULONG_PTR a5)
{
    static const char page[] = "mm_advancedgraphics.xml"; const char *b = file, *q; int i;
    for (q = file; q && *q; q++) if (*q == '/' || *q == '\\') b = q + 1;
    for (i = 0; b && page[i] && lower(b[i]) == page[i]; i++) ;
    if (b && !page[i] && !b[i]) {
        void *pak = *g_pak, *f, *r = NULL; SIZE_T n = 0, m, cap = 1 << 20; char *src = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), *d = NULL;
        if (!g_cv) cvar_setup();
        if (src && g_cv && pak && (f = PAK_FN(pak, PAK_FOPEN, fopen_t)(pak, file, "rb", 0))) {
            n = PAK_FN(pak, PAK_FREAD, fread_t)(pak, src, 1, cap - 1, f); PAK_FN(pak, PAK_FCLOSE, fclose_t)(pak, f);
            if (n > 1000 && n < cap - 1) d = add_row(src, n, &m);
        }
        if (src) VirtualFree(src, 0, MEM_RELEASE);
        if (d) { r = g_xmlbuf(xu, ret, d, m, reuse); if (r && *ret) { page_log(1, "game's own page"); return r; } }
        page_log(0, !g_cv ? "no console variable" : !n ? "page not readable" : d ? "page not accepted" : "another page layout");
    }
    return g_xmlfile(xu, ret, file, reuse, a5);
}
/* the system object's two functions, whole: push rbx ; sub rsp,30h ; mov rcx,[rcx+xmlutils] ; ... ; call [table+10h] (buffer) or [table+8] (file) */
static const BYTE XB[40] = { 0x40,0x53,0x48,0x83,0xec,0x30,0x48,0x8b,0x89,0,0,0,0,0x48,0x8b,0xda,0x8a,0x44,0x24,0x60,0x88,0x44,0x24,0x20,0x4c,0x8b,0x11,0x41,0xff,0x52,0x10,0x48,0x8b,0xc3,0x48,0x83,0xc4,0x30,0x5b,0xc3 };
static const BYTE XF[36] = { 0x40,0x53,0x48,0x83,0xec,0x30,0x48,0x8b,0x89,0,0,0,0,0x48,0x8b,0xda,0xc6,0x44,0x24,0x20,0x01,0x48,0x8b,0x01,0xff,0x50,0x08,0x48,0x8b,0xc3,0x48,0x83,0xc4,0x30,0x5b,0xc3 };
static BYTE *find_code(const BYTE *pat, SIZE_T len, int *hits)
{
    SIZE_T i; BYTE *hit = NULL;
    for (*hits = 0, i = 0; i + len <= g_text_len; i++) { BYTE *p = g_text + i; if (p[0] == pat[0] && same(p, pat, 9) && same(p + 13, pat + 13, len - 13)) { if (!(*hits)++) hit = p; } }
    return hit;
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
static void menu_install(void)
{
    static const char cls[] = ".?AVCXmlUtils@@"; int nb, nf; DWORD old, tmp; BYTE *b = find_code(XB, sizeof XB, &nb), *f = find_code(XF, sizeof XF, &nf); void **vt = class_table(cls, sizeof cls);
    if (nb != 1 || nf != 1 || !same(b + 9, f + 9, 4) || !vt || !in_text(vt[1]) || !in_text(vt[2])) {
        LOG(log_s("menu functions not recognised ("); log_u((ULONGLONG)nb); log_s(", "); log_u((ULONGLONG)nf); log_s(vt ? ", table" : ", no table"); log_s("): no menu row, choose the quality in KCDFarContactShadows.ini")); return;
    }
    if (!VirtualProtect(vt + 1, 16, PAGE_READWRITE, &old)) { LOG(log_s("menu functions: cannot install, no menu row")); return; }
    g_xmlfile = (xmlfile_t)vt[1]; g_xmlbuf = (xmlbuf_t)vt[2]; vt[1] = (void *)hook_xmlfile; vt[2] = (void *)hook_xmlbuf;
    VirtualProtect(vt + 1, 16, old, &tmp);
    LOG(log_s("menu functions: table at +"); log_x((ULONG_PTR)((BYTE *)vt - g_base)); log_s(", +"); log_x((ULONG_PTR)((BYTE *)g_xmlfile - g_base)); log_s(" and +"); log_x((ULONG_PTR)((BYTE *)g_xmlbuf - g_base)));
}
#include "lights_run.h"
/* follow the ini file and the menu row while the game runs */
static void watch(void)
{
    int nls = 0;
    WIN32_FILE_ATTRIBUTE_DATA fa; int v; char num[2] = { 0, 0 };
    for (;;) {
        Sleep(250); if (g_lnew != nls) { nls = g_lnew; lights_apply(0); }
        if (g_cv && (v = CVAR_INT(g_cv)) != g_cv_last) {
            g_cv_last = v; if (v < 0 || v > 2) continue;
            if (v != g_mode) { g_mode = v; LOG(log_s("graphics settings: "); log_s(MODES[v])); save_mode(v); }
        }
        if (GetFileAttributesExW(g_ini_path, GetFileExInfoStandard, &fa) && CompareFileTime(&fa.ftLastWriteTime, &g_ini_time)) {
            if (!settings_load()) continue;
            lights_apply(1); num[0] = (char)('0' + (g_mode > 2 ? 2 : g_mode));
            if (g_cv && CVAR_INT(g_cv) != num[0] - '0') ((forceset_t)VT(g_cv, 10))(g_cv, num);
            if (g_cv) g_cv_last = CVAR_INT(g_cv);
        }
    }
}
static DWORD WINAPI worker(LPVOID arg)
{
    IMAGE_NT_HEADERS64 *nt; struct fn mr; int i;
    (void)arg;
    for (i = 0; i < 30000 && !(g_base = (BYTE *)GetModuleHandleW(L"WHGame.dll")); i++) Sleep(2);
    if (!g_base) { LOG(log_s("WHGame.dll not loaded after 60 s: nothing changed")); return 0; }
    nt = (IMAGE_NT_HEADERS64 *)(g_base + ((IMAGE_DOS_HEADER *)g_base)->e_lfanew); g_sec = IMAGE_FIRST_SECTION(nt); g_nsec = nt->FileHeader.NumberOfSections;
    for (i = 0; i < g_nsec; i++) if (same(g_sec[i].Name, (const BYTE *)".text\0\0", 8)) { g_text = g_base + g_sec[i].VirtualAddress; g_text_len = g_sec[i].Misc.VirtualSize; }
    LOG(log_s("WHGame.dll build "); log_x(nt->FileHeader.TimeDateStamp); log_s(", image "); log_x(nt->OptionalHeader.SizeOfImage));
    if (!g_text || !resolve(&mr)) { LOG(log_s("this build of the game is not supported: nothing changed, normal sun shadows")); return 0; }
    /* the shader file first: everything after it is optional */
    if (!detour(mr.p, sizeof PROLOGUE, (void *)hook_mropen, (void **)&g_mropen)) { LOG(log_s("cannot install: nothing changed")); return 0; }
    LOG(log_s("ready: mrOpen at WHGame.dll+"); log_x((ULONG_PTR)(mr.p - g_base)); log_s(", advance loader at +"); log_x((ULONG_PTR)(g_preload.p - g_base)); log_s(", file system at +"); log_x((ULONG_PTR)((BYTE *)g_pak - g_base)));
    for (i = 0; i < S_N; i++) g_set[i] = SET[i].def;
    for (i = 0; i < 20 && !settings_load(); i++) Sleep(50);
    menu_install();
    pass_install();
    if (g_set[S_LIGHTS] > 0.5f) lights_install();
    watch();
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        HMODULE pin; HANDLE th;
        DisableThreadLibraryCalls(self);
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)(void *)worker, &pin);
        g_t0 = GetTickCount(); InitializeCriticalSection(&g_log_cs); paths_init(self);
        LOG(log_s(TITLE));
        th = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (th) CloseHandle(th);
    }
    return TRUE;
}
