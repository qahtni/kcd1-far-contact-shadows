/* KCDFarContactShadows 2.1.1 - plugin (ASI) for Kingdom Come: Deliverance (KCD1), any store version.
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

#ifdef FCS_GI_TEST   /* test build only: torch shadows together with the voxel GI mod, own switch LightShadowsVoxelGI */
#define TITLE "KCDFarContactShadows 2.1.1 TEST (torches with voxel GI)"
#else
#define TITLE "KCDFarContactShadows 2.1.1"
#endif

/* ---- common work of my KCD1 plugins (~/repos/kcd1-shared) ---- */
#include "kcd_rt.h"
#include "kcd_log_time.h"
#define KCD_NAME "KCDFarContactShadows"
#include "kcd_start.h"
#include "kcd_image.h"
#include "kcd_game.h"
#include "kcd_detour.h"
#include "kcd_device.h"
/* ---- what this mod adds to the game ---- */
#include "fcs_settings.h"   /* KCDFarContactShadows.ini */
#include "fcs_shader.h"     /* the game compiles the mod's sun shadow shader */
#include "fcs_pass.h"       /* contact shadows of the sun */
#include "fcs_menu.h"       /* row in the graphics settings */
#include "lights_run.h"     /* contact shadows of torches and other local lights */

/* follow the ini file and the menu row while the game runs */
static void watch(void)
{
    int nls = 0, turn = 0, quit = 0;
    FILETIME now; int v; char num[2] = { 0, 0 };
    for (;;) {
        Sleep(250); if (g_lnew != nls) { nls = g_lnew; lights_apply(0); }
        old_free();
        if (g_cv && CONSOLE_NOW != g_console) g_cv = NULL, quit = 1;   /* the game is closing and frees its variables */
        if (quit) return;
        if (g_cv && (v = CVAR_INT(g_cv)) != g_cv_last) {
            g_cv_last = v; if (v < 0 || v > 2) continue;
            if (v != g_mode) { g_mode = v; LOG(log_s("graphics settings: "); log_s(MODES[v])); g_unsaved = 0; g_unsaved = !save_mode(v); }
        }
        if (ini_stamp(&now) && CompareFileTime(&now, &g_ini_time)) {
            if (!settings_load()) continue;
            lights_apply(1); num[0] = (char)('0' + (g_mode > 2 ? 2 : g_mode));
            if (g_cv && CONSOLE_NOW != g_console) continue;   /* making shaders takes a while: the game may be closing by now */
            if (g_cv && CVAR_INT(g_cv) != num[0] - '0') cvar_set(g_cv, num);
            if (g_cv) g_cv_last = CVAR_INT(g_cv);
        }
        if (g_unsaved && !(++turn & 7) && save_mode(g_mode)) { g_unsaved = 0; LOG(log_s("the setting is saved now")); }
    }
}
static DWORD WINAPI worker(LPVOID arg)
{
    struct fn mr; BYTE *base; int i;
    (void)arg;
    if (!(base = game_wait())) return 0;
    if (!image_init(base) || !resolve(&mr)) { LOG(log_s("this build of the game is not supported: nothing changed, normal sun shadows")); return 0; }
    /* the shader file first: everything after it is optional */
    if (!detour(mr.p, PROLOGUE, sizeof PROLOGUE, (void *)hook_mropen, (void **)&g_mropen)) { LOG(log_s("cannot install: nothing changed")); return 0; }
    LOG(log_s("ready: mrOpen at WHGame.dll+"); log_x((ULONG_PTR)(mr.p - g_base)); log_s(", advance loader at +"); log_x((ULONG_PTR)(g_preload.p - g_base)); log_s(", file system at +"); log_x((ULONG_PTR)((BYTE *)g_pak - g_base)));
    for (i = 0; i < S_N; i++) g_set[i] = SET[i].def;
    for (i = 0; i < 20 && !settings_load(); i++) Sleep(50);
    menu_install("choose the quality in " INI_NAME);
    pass_install();
    if (g_set[S_LIGHTS] > 0.5f) lights_install();
    watch();
    return 0;
}
BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        plugin_file(self, g_ini_path, KCD_W(INI_NAME)); plugin_start(self, worker, TITLE);
    }
    return TRUE;
}
