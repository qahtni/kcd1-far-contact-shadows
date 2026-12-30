#ifndef KCD_START_H
#define KCD_START_H
/* Start of a plugin. DllMain calls plugin_start(self, worker, title) on DLL_PROCESS_ATTACH: the log NAME.log next to the .asi, one copy
 * only (shared bug SB-29), and the worker thread. Define KCD_NAME (the plugin's file name without .asi) before including.
 * Needs kcd_log_time.h. */
#include "kcd_files.h"
#include "kcd_plugin.h"
#define KCD_W_(s) L##s
#define KCD_W(s) KCD_W_(s)
static void plugin_file(HINSTANCE self, WCHAR *path, const WCHAR *name) { WCHAR dir[MAX_PATH + 1]; plugin_dir(self, dir); wcpy(path, dir, name); }   /* path: MAX_PATH + 32 characters */
static int plugin_start(HINSTANCE self, LPTHREAD_START_ROUTINE worker, const char *title)   /* 0 = another copy is there already: this one does nothing */
{
    HANDLE th;
    DisableThreadLibraryCalls(self);
    plugin_pin((void *)worker);
    log_start(); plugin_file(self, g_log_path, KCD_W(KCD_NAME) L".log");
    if (!plugin_first(KCD_W(KCD_NAME))) { g_log_open = 1; LOG(log_s(title); log_s(": another copy of " KCD_NAME ".asi is already loaded, this one does nothing. Delete one of them.")); return 0; }
    LOG(log_s(title));
    th = CreateThread(NULL, 0, worker, NULL, 0, NULL); if (th) CloseHandle(th);
    return 1;
}
static BYTE *game_wait(void)   /* WHGame.dll, or NULL when it is not there after a minute */
{
    BYTE *base = NULL; int i;
    for (i = 0; i < 30000 && !(base = (BYTE *)GetModuleHandleW(L"WHGame.dll")); i++) Sleep(2);
    if (!base) LOG(log_s("WHGame.dll not loaded after 60 s: nothing changed"));
    return base;
}
#endif
