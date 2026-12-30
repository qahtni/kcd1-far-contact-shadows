#ifndef KCD_FILES_H
#define KCD_FILES_H
/* Small files next to the plugin: settings, commands, log. */
static __attribute__((unused)) void wcpy(WCHAR *d, const WCHAR *a, const WCHAR *b) { while (*a) *d++ = *a++; while (*b) *d++ = *b++; *d = 0; }   /* d = a + b */
/* The plugin's folder with the last backslash; dir needs MAX_PATH + 1 characters. */
static void plugin_dir(HINSTANCE self, WCHAR *dir)
{
    DWORD n = GetModuleFileNameW(self, dir, MAX_PATH);
    while (n && dir[n - 1] != L'\\' && dir[n - 1] != L'/') n--;
    dir[n] = 0;
}
/* Read a text file into buf (size bytes, the rest is cut off) as plain 8-bit text, whichever way Notepad or PowerShell saved it.
 * del: delete it first, so that a command runs once. Returns the start of the text; NULL = no file, it cannot be read or
 * deleted, or (del) somebody is still writing it or has not begun: the next call gets it. */
static char *text_file(const WCHAR *path, char *buf, DWORD size, int del)
{
    DWORD n = 0, k, m = 0; int ok, be; HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE | (del ? 0 : FILE_SHARE_WRITE), NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    ok = ReadFile(h, buf, size - 1, &n, NULL); CloseHandle(h);
    if (!ok || (del && !n)) return NULL;
    buf[n] = 0;
    if (del && !DeleteFileW(path)) {   /* read-only? A file that stays would run again and again */
        SetFileAttributesW(path, FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(path)) return NULL;
    }
    be = n >= 2 && (BYTE)buf[0] == 0xFE && (BYTE)buf[1] == 0xFF;
    if (be || (n >= 2 && (BYTE)buf[0] == 0xFF && (BYTE)buf[1] == 0xFE)) {   /* UTF-16: Notepad's two "UTF-16", or > in Windows PowerShell */
        for (k = 2; k + 1 < n; k += 2) buf[m++] = buf[k + !be] ? '?' : buf[k + be];
        buf[m] = 0;
    } else if (n >= 3 && (BYTE)buf[0] == 0xEF && (BYTE)buf[1] == 0xBB && (BYTE)buf[2] == 0xBF) return buf + 3;   /* UTF-8 with a byte order mark */
    return buf;
}
/* The next line of a text, ended with 0 in place; *p moves on. NULL at the end. Empty lines are returned too. */
static char *text_line(char **p)
{
    char *s = *p, *e = s;
    if (!*s) return NULL;
    while (*e && *e != '\n' && *e != '\r') e++;
    if (*e) *e++ = 0;
    *p = e;
    return s;
}
#endif
