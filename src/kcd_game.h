#ifndef KCD_GAME_H
#define KCD_GAME_H
/* The game's file system and console, as numbered in game version 1.9. The plugin finds the place of gEnv->pCryPak itself and stores it in
 * g_pak. Needs in_image/in_text (kcd_image.h). */
/* ---- the game's file system (ICryPak), as numbered in game version 1.9 ---- */
#define PAK_FOPEN  0x128   /* FILE *FOpen(name, mode, flags) */
#define PAK_FREAD  0x138   /* size_t FReadRaw(buf, size, count, FILE *) */
#define PAK_FCLOSE 0x1c0   /* int FClose(FILE *) */
typedef void *(*fopen_t)(void *, const char *, const char *, unsigned);
typedef SIZE_T (*fread_t)(void *, void *, SIZE_T, SIZE_T, void *);
typedef int (*fclose_t)(void *, void *);
static void **g_pak;       /* -> gEnv->pCryPak */
#define PAK_FN(pak, off, type) ((type)*(void **)(*(BYTE **)(pak) + (off)))
#define VT(p, i) ((*(void ***)(p))[i])
typedef int (*getival_t)(void *);
#define CVAR_INT(cv) (((getival_t)VT(cv, 2))(cv))
typedef void *(*getcvar_t)(void *, const char *); typedef void *(*regint_t)(void *, const char *, int, int, const char *, void *); typedef void (*forceset_t)(void *, const char *);
/* the console: gEnv->pConsole lies 0x58 after gEnv->pCryPak; prove it by asking for a variable that must exist */
#define CONSOLE_NOW (*(void *volatile *)((BYTE *)g_pak + 0x58))
static void *console(void) { void *c = *(void **)((BYTE *)g_pak + 0x58); return c && in_image(*(void **)c) && in_text(VT(c, 3)) && in_text(VT(c, 23)) ? c : NULL; }
static void *cvar_find(void *con, const char *name) { return ((getcvar_t)VT(con, 23))(con, name); }
static void *cvar_int(void *con, const char *name, int value, const char *help) { void *cv = cvar_find(con, name); return cv ? cv : ((regint_t)VT(con, 3))(con, name, value, 0, help, NULL); }   /* found or made */
static void cvar_set(void *cv, const char *text) { ((forceset_t)VT(cv, 10))(cv, text); }
static int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c == '\\' ? '/' : c; }   /* letters and slashes alike, for file names */
/* a whole file into buf, through the game's file system (mods included): the bytes read, at most cap */
static SIZE_T pak_read(const char *name, void *buf, SIZE_T cap)
{
    void *pak = *g_pak, *f; SIZE_T n;
    if (!pak || !(f = PAK_FN(pak, PAK_FOPEN, fopen_t)(pak, name, "rb", 0))) return 0;
    n = PAK_FN(pak, PAK_FREAD, fread_t)(pak, buf, 1, cap, f); PAK_FN(pak, PAK_FCLOSE, fclose_t)(pak, f);
    return n;
}
#endif
