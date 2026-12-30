/* Far Contact Shadows: KCDFarContactShadows.ini, its keys and the Quality line that the menu row writes. */
#define LIGHT_TEXT "; Experimental: contact shadows for torches, candles and other lights, also those without shadows of their own. 0 = off, 1 = on (after changing it to 1, start the game again).\r\nLightShadows = 0\r\n"
static const char INI_TEXT[] =
    "; Far Contact Shadows settings. Changes in this file work at once, also while the game runs.\r\n\r\n"
    "; Off (the game's own contact shadows, about 3 m), Performance (shorter shadows, cheaper) or Quality (longer shadows).\r\n"
    "; The Contact Shadows row in the game's graphics settings writes this line.\r\n"
    "Quality = Quality\r\n\r\n"
    "; How dark the shadows are, 0 to 1.\r\nStrength = 1.0\r\n\r\n"
    "; How thick objects count as, 0.25 to 4. Higher closes gaps in shadows, too high adds false shadows behind thin objects.\r\nThickness = 1.0\r\n\r\n"
    LIGHT_TEXT;
enum { S_STR, S_THICK, S_LIGHTS, S_LSTR, S_LLEN, S_LTHICK, S_LDIST, S_LPIX, S_LSTEPS, S_LKINDS, S_LFREE, S_LBIAS, S_LSOFT, S_LSCAT,
#ifdef FCS_GI_TEST
    S_LGI,
#endif
    S_N };
static const struct { const char *key; float lo, hi, def; } SET[S_N] = { { "strength", 0, 1, 1 }, { "thickness", 0.25f, 4, 1 }, { "lightshadows", 0, 1, 0 }, { "lightstrength", 0, 1, 1 }, { "lightlength", 0.01f, 5, 0.5f }, { "lightthickness", 0.05f, 10, 1 }, { "lightdistance", 1, 200, 30 }, { "lightpixels", 0.01f, 1, 0.12f },
    { "lightsteps", 4, 128, 32 }, { "lightkinds", 0, 7, 3 }, { "lightfree", 0, 2, 0.12f }, { "lightbias", 0, 20, 1 }, { "lightsoft", 0.5f, 10, 1 }, { "lightscatter", 0, 1, 1 },
#ifdef FCS_GI_TEST
    { "lightshadowsvoxelgi", 0, 1, 0 },
#endif
};
static const char *const MODES[] = { "Off", "Performance", "Quality" };
#define MODE_N 3
static float g_set[S_N]; static volatile int g_mode = 2;
#define INI_NAME KCD_NAME ".ini"
#include "kcd_ini_edit.h"
static int g_unsaved, g_file_mode;   /* the choice in the menu could not be saved: it counts until the game ends or the file gets another one, watch() tries again */
static int settings_load(void)   /* 0 = the file could not be read: the settings stay as they are, watch() tries again */
{
    const char *p; int i, mode = 2, k, r = ini_read(), light = 0; float v[S_N];
    g_ini_quiet = g_unsaved; if (r < 0) return 0;
    if (!r) { ini_new(INI_TEXT, sizeof INI_TEXT - 1); if (ini_read() < 1) { g_ini[0] = 0; light = 1; } }
    for (i = 0; i < S_N; i++) v[i] = SET[i].def;
    p = ini_start();
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
        for (i = 0; i < S_N; i++) if (key_is(p, SET[i].key)) { if (i == S_LIGHTS) light = 1; v[i] = ini_number(ini_value(p), SET[i].lo, SET[i].hi, SET[i].def); }
        if (key_is(p, "quality")) { const char *q = ini_value(p); for (i = 0; i < MODE_N; i++) { for (k = 0; MODES[i][k] && lower(q[k]) == lower(MODES[i][k]); k++) ; if (!MODES[i][k]) mode = i; } }
        while (*p && *p != '\n') p++;
    }
    if (g_unsaved && mode == g_file_mode) mode = g_mode; else { g_file_mode = mode; g_unsaved = 0; }   /* not saved yet: the file still has the old choice */
    for (i = 0; i < S_N; i++) ((volatile float *)g_set)[i] = v[i];   /* the render thread reads them: each value in one piece */
    g_mode = mode;
    LOG(log_s("settings: "); log_s(MODES[mode]); for (i = 0; i < S_N; i++) { log_s(", "); log_s(SET[i].key); log_s(" "); log_dec3(g_set[i]); });
    if (!light) { static int once; g_ini_quiet = g_unsaved; if (!once++) ini_add("\r\n" LIGHT_TEXT, sizeof LIGHT_TEXT + 1); }   /* a file from an older version: add the new switch */
    return 1;
}
static int save_mode(int mode)   /* 1 = saved: the Quality line of the file */
{
    DWORD n = 0; const char *t = MODES[mode], *k = "Quality = "; char line[40]; int j;
    for (j = 0; k[j]; j++) line[n++] = k[j];
    for (j = 0; t[j]; j++) line[n++] = t[j];
    line[n++] = '\r'; line[n++] = '\n';
    g_ini_quiet = g_unsaved; j = ini_replace("quality", line, n, INI_TEXT, sizeof INI_TEXT - 1);
    if (j) g_file_mode = mode;
    return j;
}
