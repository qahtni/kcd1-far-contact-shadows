#ifndef KCD_LOG_TIME_H
#define KCD_LOG_TIME_H
/* Log file next to the plugin, safe from several threads: LOG(log_s("text"); log_u(5)) writes one line that starts with the time since
 * the plugin was loaded. Set g_log_path and call log_start() first. g_log_open = 1 before the first line adds to an old file. No C runtime. */
static WCHAR g_log_path[MAX_PATH + 32]; static CRITICAL_SECTION g_log_cs; static DWORD g_t0;
static int g_log_open; static char g_line[600]; static DWORD g_len;
#include "kcd_log.h"
#include "kcd_log_file.h"
static void log_start(void) { g_t0 = GetTickCount(); InitializeCriticalSection(&g_log_cs); }
static void log_begin(void) { EnterCriticalSection(&g_log_cs); g_len = 0; log_u(GetTickCount() - g_t0); log_s(" ms: "); }
#define LOG(...) do { log_begin(); __VA_ARGS__; log_end(); LeaveCriticalSection(&g_log_cs); } while (0)
static void log_dec3(float v) { ULONGLONG m = (ULONGLONG)(v * 1000.0f + 0.5f); log_u(m / 1000); log_s("."); m %= 1000; if (m < 100) log_s("0"); if (m < 10) log_s("0"); log_u(m); }   /* three decimals, rounded, not negative; log_f() of kcd_log_num.h cuts after four */
#endif
