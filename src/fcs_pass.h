/* Far Contact Shadows, part 2: the sun shadow pass gets the settings, and after its last cascade Bend Studio's shadows are drawn (bend/bend_run.h). */
/* ---- the sun shadow pass: one call per cascade ---- */
typedef void (*pass_t)(BYTE *renderer, void *light, BYTE *frustum, ULONG_PTR shadow, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7);
static pass_t g_pass; static DWORD g_slots; static void *g_cv_ss;   /* r_ShadowsScreenSpace: 0 at the Low shadow setting */
#define SLOT_A 7
#define SLOT_B 8
/* mov rax,rsp ; mov [rax+20h],r9b ; mov [rax+10h],rdx ; push rbp ; push rbx ; push rsi */
static const BYTE PASS_PROLOGUE[14] = { 0x48,0x8b,0xc4, 0x44,0x88,0x48,0x20, 0x48,0x89,0x50,0x10, 0x55, 0x53, 0x56 };
#include "bend/bend_run.h"

/* The engine draws the sun shadows cascade by cascade, near to far, each limited by the stencil to the pixels it covers. The shader gets two vectors:
 * A = 7312 + mode + 16 * kind, length, strength, thickness; B = the cascade's edge fade (the game writes it itself), foliage, soft end, edge fade.
 * Normally strength is 0: no ray in the shader, and after the last cascade Bend's shadows for the whole screen.
 * Without Bend's part: the shader's ray in every cascade, and in Quality once more without a stencil limit (kind 1) for everything past the last cascade. */
#define FR_TYPE(f) (*(int *)(f))
#define FR_BLEND(f) (*((f) + 0xaa))
#define FR_LOD(f) (*(int *)((f) + 0x1074))
static void find_low(void);
static __attribute__((noinline)) void hook_pass(BYTE *rd, void *light, BYTE *frustum, ULONG_PTR shadow, ULONG_PTR a5, ULONG_PTR a6, ULONG_PTR a7)
{
    static int seen, last, alone, wait; float *a = (float *)(rd + g_slots) + SLOT_A * 4, *b = (float *)(rd + g_slots) + SLOT_B * 4, keep[8];
    int i, mode = g_mode, bend, lod = FR_LOD(frustum), sun = (shadow & 255) && !(a5 & 255) && !(a6 & 255) && (unsigned)FR_TYPE(frustum) <= 2, end;
    if (!g_mod_seen) { if (wait > 0 || !mod_source_loaded()) { wait = wait > 0 ? wait - 1 : 300; g_pass(rd, light, frustum, shadow, a5, a6, a7); return; } }   /* without the mod's shader the game's own shadows stay as they are */
    if (!g_cv_ss) find_low();
    if (g_cv_ss && CVAR_INT(g_cv_ss) == 0) mode = 0;
    if (sun) alone = lod ? 0 : alone < 20 ? alone + 1 : alone;
    bend = mode && alone < 20 && bend_ready(rd);   /* only one cascade for a while: nothing says which call is the last, so the shader's ray does it */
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
    if (!detour(pass.p, PASS_PROLOGUE, sizeof PASS_PROLOGUE, (void *)hook_pass, (void **)&g_pass)) { LOG(log_s("sun shadow pass: cannot install, default settings")); return; }
    LOG(log_s("live settings: sun shadow pass at +"); log_x((ULONG_PTR)(pass.p - g_base)); log_s(", constants at renderer+"); log_x(g_slots));
}

