#ifndef KCD_MENU_PAGE_H
#define KCD_MENU_PAGE_H
/* Rows of a mod on the game's page Options > Advanced Graphics.
 * The page MM_AdvancedGraphics.xml is a flow graph. The game parses it once, when the menus load; the rows are added to the text in memory.
 * Both ways into the parser are hooked: LoadXmlFromFile for the game's own load, LoadXmlFromBuffer because the DLSS mod loads the page
 * itself (with its own rows added) and hands it over as text. The hooks sit in the function table of the class behind the system object's
 * two functions (CXmlUtils), and the code of those two is only read: the DLSS mod compares it to find them, in whatever order both start.
 *
 * Needs kcd_image.h and kcd_game.h. The plugin defines MENU_ANCHOR (the text of the edge that it replaces) and these three before including: */
/* 146: the page opens; 732: Reset, confirmed; 785: apply (the wiring of the page's own rows). An input takes one edge only */
static int menu_ready(void);                                          /* on the game's main thread right before the page loads: 1 = the console variables exist */
static char *menu_rows(const char *src, SIZE_T n, SIZE_T *out);       /* the page with the rows (page_insert), or NULL */
static void menu_told(int ok, const char *how);                       /* for the log */
#define EDGE(in, out, pin, pout) "    <Edge nodeIn=\"" in "\" nodeOut=\"" out "\" portIn=\"" pin "\" portOut=\"" pout "\" enabled=\"1\" />\r\n"
typedef void *(*xmlfile_t)(void *xu, void **ret, const char *file, ULONG_PTR reuse, ULONG_PTR a5);
typedef void *(*xmlbuf_t)(void *xu, void **ret, const char *buf, SIZE_T size, ULONG_PTR reuse);
static xmlfile_t g_xmlfile; static xmlbuf_t g_xmlbuf;
static const char *find(const char *h, SIZE_T n, const char *s, SIZE_T len) { SIZE_T i; for (i = 0; i + len <= n; i++) if (h[i] == s[0] && same((const BYTE *)h + i, (const BYTE *)s, len)) return h + i; return NULL; }
#define FIND(h, n, s) find(h, n, s, sizeof(s) - 1)
/* the page with a mod's rows, or NULL. anchor: the edge that is replaced by the texts in chain; own: a node that is there when the rows already are; nodes, chain and edges: whole lines. The buffer stays: the parser may keep pointers into it */
static SIZE_T text_len(const char *s) { SIZE_T n = 0; while (s[n]) n++; return n; }
static char *page_insert(const char *src, SIZE_T n, SIZE_T *out, const char *anchor, const char *own, const char *my_nodes, const char *my_chain, const char *my_edges)
{
    const char *nodes = FIND(src, n, "</Nodes>"), *edges = FIND(src, n, "</Edges>"), *e = find(src, n, anchor, text_len(anchor)), *e2; char *d, *w; SIZE_T ln = text_len(my_nodes), lc = text_len(my_chain), le = text_len(my_edges);
    if (!nodes || !edges || !e || !(nodes < e && e < edges) || !FIND(src, n, "Node Id=\"146\"") || !FIND(src, n, "Node Id=\"732\"") || !FIND(src, n, "Node Id=\"785\"") || find(src, n, own, text_len(own))) return NULL;
    /* the whole element around the anchor, also when the page has no line breaks */
    for (e2 = e; e2 < edges && *e2 != '>'; e2++) ;
    while (e > nodes && *e != '<') e--;
    if (e2 == edges || e == nodes) return NULL;
    e2++;
    if (!(d = w = VirtualAlloc(NULL, n + ln + lc + le + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE))) return NULL;
#define PUT(p, len) (memcpy(w, p, len), w += (len))
    PUT(src, nodes - src); PUT(my_nodes, ln); PUT(nodes, e - nodes); PUT(my_chain, lc); PUT(e2, edges - e2); PUT(my_edges, le); PUT(edges, src + n - edges);
#undef PUT
    *w = 0; *out = (SIZE_T)(w - d);
    return d;
}
static __attribute__((noinline)) void *hook_xmlbuf(void *xu, void **ret, const char *buf, SIZE_T size, ULONG_PTR reuse)
{
    if (buf && size > 20000 && size < (4u << 20) && buf[0] == '<' && FIND(buf, size, MENU_ANCHOR) && FIND(buf, size, "SW_SHD")) {
        SIZE_T n; char *d; void *r;
        if (menu_ready() && (d = menu_rows(buf, size, &n))) { r = g_xmlbuf(xu, ret, d, n, reuse); if (r && *ret) { menu_told(1, "together with another mod's rows"); return r; } }
        menu_told(0, "page from another mod");
    }
    return g_xmlbuf(xu, ret, buf, size, reuse);
}
static __attribute__((noinline)) void *hook_xmlfile(void *xu, void **ret, const char *file, ULONG_PTR reuse, ULONG_PTR a5)
{
    static const char page[] = "mm_advancedgraphics.xml"; const char *b = file, *q; int i;
    for (q = file; q && *q; q++) if (*q == '/' || *q == '\\') b = q + 1;
    for (i = 0; b && page[i] && lower(b[i]) == page[i]; i++) ;
    if (b && !page[i] && !b[i]) {
        void *r; int ready = menu_ready(); SIZE_T n = 0, m, cap = 1 << 20; char *src = VirtualAlloc(NULL, cap, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE), *d = NULL;
        if (src && ready && (n = pak_read(file, src, cap - 1)) > 1000 && n < cap - 1) d = menu_rows(src, n, &m);
        if (src) VirtualFree(src, 0, MEM_RELEASE);
        if (d) { r = g_xmlbuf(xu, ret, d, m, reuse); if (r && *ret) { menu_told(1, "game's own page"); return r; } }
        menu_told(0, !ready ? "no console variable" : !n ? "page not readable" : d ? "page not accepted" : "another page layout");
    }
    return g_xmlfile(xu, ret, file, reuse, a5);
}
/* the system object's two functions, whole: push rbx ; sub rsp,30h ; mov rcx,[rcx+xmlutils] ; ... ; call [table+10h] (buffer) or [table+8] (file) */
static const BYTE XB[40] = { 0x40,0x53,0x48,0x83,0xec,0x30,0x48,0x8b,0x89,0,0,0,0,0x48,0x8b,0xda,0x8a,0x44,0x24,0x60,0x88,0x44,0x24,0x20,0x4c,0x8b,0x11,0x41,0xff,0x52,0x10,0x48,0x8b,0xc3,0x48,0x83,0xc4,0x30,0x5b,0xc3 };
static const BYTE XF[36] = { 0x40,0x53,0x48,0x83,0xec,0x30,0x48,0x8b,0x89,0,0,0,0,0x48,0x8b,0xda,0xc6,0x44,0x24,0x20,0x01,0x48,0x8b,0x01,0xff,0x50,0x08,0x48,0x8b,0xc3,0x48,0x83,0xc4,0x30,0x5b,0xc3 };
static BYTE *find_code(const BYTE *pat, SIZE_T len, int *hits)
{
    SIZE_T i; BYTE *hit = NULL;
    for (*hits = 0, i = 0; i + len <= g_text_len; i++) { BYTE *p = g_text + i; if (p[0] == pat[0] && same(p, pat, 9) && same(p + 13, pat + 13, len - 13)) { if (!(*hits)++) hit = p; } }
    return hit;
}
/* a function of the game, or the hook of another mod that was here first (the voxel GI mod changes the same two entries) */
static int is_code(const void *p) { MEMORY_BASIC_INFORMATION m; return in_text(p) || (p && VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && (m.Protect & 0xf0)); }
static void menu_install(const char *instead)   /* instead: what to tell the player when there will be no row */
{
    static const char cls[] = ".?AVCXmlUtils@@"; static const WCHAR one[] = L"Local\\KCDMenuPage-"; WCHAR name[40]; HANDLE turn; int nb, nf; DWORD old; BYTE *b = find_code(XB, sizeof XB, &nb), *f = find_code(XF, sizeof XF, &nf); void **vt = class_table(cls, sizeof cls);
    if (nb != 1 || nf != 1 || !same(b + 9, f + 9, 4) || !vt || !is_code(vt[1]) || !is_code(vt[2])) {
        LOG(log_s("menu functions not recognised ("); log_u((ULONGLONG)nb); log_s(", "); log_u((ULONGLONG)nf); log_s(vt ? ", table" : ", no table"); log_s("): no menu row, "); log_s(instead)); return;
    }
    if (!VirtualProtect(vt + 1, 16, PAGE_READWRITE, &old)) { LOG(log_s("menu functions: cannot install, no menu row")); return; }
    /* two mods must not mix their two swaps: rows of one of them would be lost */
    for (nb = 0; one[nb]; nb++) name[nb] = one[nb];
    for (old = GetCurrentProcessId(); old; old >>= 4) name[nb++] = L"0123456789abcdef"[old & 15];
    name[nb] = 0; if ((turn = CreateMutexW(NULL, FALSE, name))) WaitForSingleObject(turn, 1000);
    /* another mod may do the same right now: swap only what was read, and leave the page writable for it */
    do g_xmlbuf = (xmlbuf_t)vt[2]; while (InterlockedCompareExchangePointer(&vt[2], (void *)hook_xmlbuf, (void *)g_xmlbuf) != (void *)g_xmlbuf);
    do g_xmlfile = (xmlfile_t)vt[1]; while (InterlockedCompareExchangePointer(&vt[1], (void *)hook_xmlfile, (void *)g_xmlfile) != (void *)g_xmlfile);
    if (turn) { ReleaseMutex(turn); CloseHandle(turn); }
    LOG(log_s("menu functions: table at +"); log_x((ULONG_PTR)((BYTE *)vt - g_base)); log_s(", +"); log_x((ULONG_PTR)((BYTE *)g_xmlfile - g_base)); log_s(" and +"); log_x((ULONG_PTR)((BYTE *)g_xmlbuf - g_base)); if (!in_text((BYTE *)g_xmlfile) || !in_text((BYTE *)g_xmlbuf)) log_s(" (behind another mod)"));
}
#endif
