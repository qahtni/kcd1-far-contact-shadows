/* Far Contact Shadows, part 1: the game compiles the mod's sun shadow shader (Shaders/HWScripts/CryFX/ShadowMaskGen.cfx in the mod's pak) instead of
 * using its own compiled one: its function that opens shader cache files (CResFile::mrOpen) fails for exactly those two files. */
#define MARKER "FarContactShadows (kcd1-sss)"   /* comment in the mod's ShadowMaskGen.cfx */
#define SOURCE "Shaders/HWScripts/CryFX/ShadowMaskGen.cfx"
/* is the mod's shader source the one the game would compile? 1 = yes */
static int g_mod_seen;
static int mod_source_loaded(void)
{
    static LONG warned; BYTE *buf; SIZE_T n = 0, i, cap = 1 << 20; int found = 0;
    if (g_mod_seen) return 1;
    if ((buf = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) {
        n = pak_read(SOURCE, buf, cap - 1);
        for (i = 0; n < cap && i + sizeof MARKER - 1 <= n; i++) if (buf[i] == MARKER[0] && same(buf + i, (const BYTE *)MARKER, sizeof MARKER - 1)) { found = 1; break; }
        VirtualFree(buf, 0, MEM_RELEASE);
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

/* mrOpen's first instructions: mov [rsp+10h],rbx ; mov [rsp+18h],rsi ; push rbp ; push rdi ; push r12 (14 bytes, position independent) */
static const BYTE PROLOGUE[14] = { 0x48,0x89,0x5c,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x55, 0x57, 0x41,0x54 };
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
