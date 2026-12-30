#ifndef KCD_LOG_FILE_H
#define KCD_LOG_FILE_H
/* File sink for the common line buffer. The caller owns the log path and lock. */
static void log_end(void)
{
    HANDLE h; DWORD w;
    g_line[g_len++] = '\r'; g_line[g_len++] = '\n';
    h = CreateFileW(g_log_path, GENERIC_WRITE, FILE_SHARE_READ, NULL, g_log_open ? OPEN_ALWAYS : CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { g_log_open = 1; SetFilePointer(h, 0, NULL, FILE_END); WriteFile(h, g_line, g_len, &w, NULL); CloseHandle(h); }
    g_len = 0;
}
#endif
