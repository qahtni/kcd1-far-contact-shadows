#ifndef KCD_INI_EDIT_H
#define KCD_INI_EDIT_H
/* A settings file (Key = value) that the player edits while the game runs and that the plugin changes too: reading, the time of the last
 * change, and replacing one line without touching the rest. A file that another program holds, is too long or is UTF-16 is never written.
 * Set g_ini_path and define INI_NAME (for the log) before including. Needs LOG, log_s, lower() (kcd_game.h). */
static WCHAR g_ini_path[MAX_PATH + 32]; static FILETIME g_ini_time, g_ini_seen; static char g_ini[8192]; static DWORD g_ini_len;
static int key_is(const char *p, const char *key) { while (*key) if (lower(*p++) != *key++) return 0; while (*p == ' ' || *p == '\t') p++; return *p == '='; }
static float number(const char *p) { float v = 0, f = 0.1f; int neg = *p == '-'; if (neg) p++; while (*p >= '0' && *p <= '9') v = v * 10 + (float)(*p++ - '0'); if (*p == '.' || *p == ',') for (p++; *p >= '0' && *p <= '9'; p++, f *= 0.1f) v += f * (float)(*p - '0'); return neg ? -v : v; }
static int g_ini_big;   /* the file is longer than the buffer, or saved as UTF-16: read what is possible, never write it back */
static int ini_stamp(FILETIME *t)   /* time of the last change; asks the file itself, so a link to it works too */
{
    HANDLE h = CreateFileW(g_ini_path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); int ok;
    if (h == INVALID_HANDLE_VALUE) return 0;
    ok = GetFileTime(h, NULL, NULL, t); CloseHandle(h); return ok;
}
static int ini_take(HANDLE h)   /* the text of the open file into g_ini, 0 = failed */
{
    DWORD n = 0; SetFilePointer(h, 0, NULL, FILE_BEGIN);
    if (!ReadFile(h, g_ini, sizeof g_ini - 1, &n, NULL)) return 0;
    g_ini_big = GetFileSize(h, NULL) > n; GetFileTime(h, NULL, NULL, &g_ini_time);
    if (n > 1 && (((BYTE)g_ini[0] == 0xff && (BYTE)g_ini[1] == 0xfe) || ((BYTE)g_ini[0] == 0xfe && (BYTE)g_ini[1] == 0xff))) {   /* UTF-16: keep the plain letters */
        DWORD i, hi = (BYTE)g_ini[0] == 0xff; for (i = 2; i + 1 < n; i += 2) g_ini[i / 2 - 1] = g_ini[i + hi] ? '?' : g_ini[i + 1 - hi];
        n = i / 2 - 1; g_ini_big = 1;
    }
    g_ini_len = n; g_ini[n] = 0;
    return 1;
}
static int ini_read(void)   /* 1 = read, 0 = there is no file, -1 = another program holds it at the moment */
{
    HANDLE h = CreateFileW(g_ini_path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL); int ok;
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
    ok = ini_take(h); CloseHandle(h); return ok ? 1 : -1;
}
static int g_ini_quiet;   /* 1 = a write failed before and is only tried again: no more log lines */
static HANDLE ini_open(int fresh)   /* for a change: nobody else can write or replace the file until ini_done() */
{
    return CreateFileW(g_ini_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, fresh ? CREATE_NEW : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}
/* The new text into the open file. The size is set first: with a full disk that fails before anything of the old text is touched */
static int ini_put(HANDLE h, const char *a, DWORD an, const char *b, DWORD bn, const char *c, DWORD cn)
{
    DWORD size = GetFileSize(h, NULL), all = an + bn + cn, w = 0, w2 = 0, w3 = 0; int ok;
    if (all > size && (SetFilePointer(h, (LONG)all, NULL, FILE_BEGIN) != all || !SetEndOfFile(h))) { SetFilePointer(h, (LONG)size, NULL, FILE_BEGIN); SetEndOfFile(h); return 0; }
    SetFilePointer(h, 0, NULL, FILE_BEGIN);
    ok = WriteFile(h, a, an, &w, NULL) && w == an && (!bn || (WriteFile(h, b, bn, &w2, NULL) && w2 == bn)) && (!cn || (WriteFile(h, c, cn, &w3, NULL) && w3 == cn));
    return ok && (all >= size || SetEndOfFile(h));
}
static int ini_done(HANDLE h, int ok)   /* close; what another program changed since the last look (stamp 0) is read again by the next look at the file */
{
    int other = CompareFileTime(&g_ini_seen, &g_ini_time); CloseHandle(h);
    if (!ok) { if (!g_ini_quiet) LOG(log_s(INI_NAME " cannot be written: the setting is not saved")); }
    if (other || !ini_stamp(&g_ini_time)) g_ini_time.dwLowDateTime = g_ini_time.dwHighDateTime = 0;
    return ok;
}
static HANDLE ini_edit(void)   /* open and read again, for a change; g_ini_time stays, g_ini_seen is the time of what was read. INVALID_HANDLE_VALUE: not possible, logged */
{
    HANDLE h = ini_open(0); FILETIME keep = g_ini_time; const char *why = NULL;
    if (h == INVALID_HANDLE_VALUE) why = " is not writable: the setting is not saved";
    else if (!ini_take(h)) why = " cannot be read: the setting is not saved";
    else if (g_ini_big) why = " is too long or saved as UTF-16: the setting is not saved";
    g_ini_seen = g_ini_time; g_ini_time = keep;
    if (!why) return h;
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!g_ini_quiet) LOG(log_s(INI_NAME); log_s(why));
    return INVALID_HANDLE_VALUE;
}
static int ini_new(const char *t, DWORD n)   /* a new file; 0 = there is one already, or it cannot be made */
{
    HANDLE h = ini_open(1); int ok; if (h == INVALID_HANDLE_VALUE) return 0;
    ok = ini_put(h, t, n, NULL, 0, NULL, 0); CloseHandle(h); ini_stamp(&g_ini_time); return ok;
}
/* add text at the end of the file, on a line of its own */
static int ini_add_to(HANDLE h, const char *t, DWORD n)
{
    return g_ini_len && g_ini[g_ini_len - 1] != '\n' ? ini_put(h, g_ini, g_ini_len, "\r\n", 2, t, n) : ini_put(h, g_ini, g_ini_len, t, n, NULL, 0);
}
static int ini_add(const char *t, DWORD n) { HANDLE h = ini_edit(); return h != INVALID_HANDLE_VALUE && ini_done(h, ini_add_to(h, t, n)); }
static char *ini_start(void) { return g_ini + ((BYTE)g_ini[0] == 0xef && (BYTE)g_ini[1] == 0xbb && (BYTE)g_ini[2] == 0xbf ? 3 : 0); }   /* after the UTF-8 mark */
static const char *ini_value(const char *p) { while (*p != '=') p++; p++; while (*p == ' ' || *p == '\t') p++; return p; }   /* only after key_is() said yes */
static float ini_number(const char *q, float lo, float hi, float def)   /* on, off or a number, kept within lo and hi; anything else = def */
{
    float x; if (lower(q[0]) == 'o' && (lower(q[1]) == 'n' || lower(q[1]) == 'f')) x = lower(q[1]) == 'n'; else if ((*q >= '0' && *q <= '9') || *q == '.' || *q == ',' || *q == '-') x = number(q); else x = def;
    return x < lo ? lo : x > hi ? hi : x;
}
/* 1 = saved. Put line (with its line end) in the place of the line of this key (with several of them the last one, which is the one that counts), keep the rest of the file. fresh: the whole text of a new file */
static int ini_replace(const char *key, const char *line, DWORD n, const char *fresh, DWORD fresh_n)
{
    DWORD i, e, at = 0, end = 0; HANDLE h; FILETIME t;
    if (!ini_stamp(&t) && GetLastError() == ERROR_FILE_NOT_FOUND) ini_new(fresh, fresh_n);
    if ((h = ini_edit()) == INVALID_HANDLE_VALUE) return 0;
    for (i = (DWORD)(ini_start() - g_ini); i < g_ini_len; i = e) {
        DWORD b = i; while (g_ini[b] == ' ' || g_ini[b] == '\t') b++;
        for (e = i; e < g_ini_len && g_ini[e] != '\n'; e++) ;
        if (e < g_ini_len) e++;
        if (key_is(g_ini + b, key)) { at = i; end = e; }
    }
    return ini_done(h, end ? ini_put(h, g_ini, at, line, n, g_ini + end, g_ini_len - end) : ini_add_to(h, line, n));
}
#endif
