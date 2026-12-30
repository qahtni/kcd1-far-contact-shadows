/* Far Contact Shadows, part 3: the Contact Shadows row in the graphics settings. How a row gets into the page: kcd_menu_page.h. */
#define CVAR "r_FarContactShadows"
#define MENU_ANCHOR "nodeIn=\"601\" nodeOut=\"813\""   /* last choice of Shadows -> next row */
#include "kcd_menu_page.h"
static const char ROW_NODES[] =
    "    <Node Id=\"1100\" Class=\"UI:Functions:MainMenu:AddChoicesButton\" pos=\"-740,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Contact Shadows\" tooltip=\"Far Contact Shadows. Off: the game's own, about 3 m. Performance: shorter shadows. Quality: longer shadows.\" disable=\"0\" sound=\"\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1101\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-440,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"0\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Off\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1102\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-290,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"1\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Performance\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1103\" Class=\"UI:Functions:MainMenu:AddChoiceOption\" pos=\"-140,-1100,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" choiceId=\"2\" buttonId=\"SW_FCS\" containerIndex=\"0\" uiText=\"Quality\" tooltip=\"\" disable=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1104\" Class=\"Debug:ConsoleVariable\" pos=\"1510,1400,0\" flags=\"0\">\r\n      <Inputs CVar=\"" CVAR "\" Value=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1105\" Class=\"UI:Functions:MainMenu:SetChoice\" pos=\"1990,1400,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" id=\"SW_FCS\" containerIndex=\"0\" choiceId=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1106\" Class=\"UI:Functions:MainMenu:GetChoice\" pos=\"760,5800,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" id=\"SW_FCS\" containerIndex=\"0\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1107\" Class=\"Debug:ConsoleVariable\" pos=\"1510,1500,0\" flags=\"0\">\r\n      <Inputs CVar=\"" CVAR "\" Value=\"2\" />\r\n    </Node>\r\n"
    "    <Node Id=\"1108\" Class=\"UI:Functions:MainMenu:SetChoice\" pos=\"1990,1500,0\" flags=\"0\">\r\n      <Inputs instanceID=\"-1\" id=\"SW_FCS\" containerIndex=\"0\" choiceId=\"2\" />\r\n    </Node>\r\n";
static const char ROW_CHAIN[] = EDGE("1100", "813", "Call", "OnCall") EDGE("1101", "1100", "Call", "OnCall") EDGE("1102", "1101", "Call", "OnCall") EDGE("1103", "1102", "Call", "OnCall") EDGE("601", "1103", "Call", "OnCall");
/* 146: the page opens; 732: Reset, confirmed; 785: apply (the wiring of the page's other rows). An input takes one edge only, so Reset has its own two nodes, 1107 and 1108 */
static const char ROW_EDGES[] =
    EDGE("1104", "146", "Get", "OnCall") EDGE("1105", "1104", "Call", "CurValue") EDGE("1105", "1104", "choiceId", "CurValue")
    EDGE("1107", "732", "Set", "onEvent") EDGE("1108", "1107", "Call", "CurValue") EDGE("1108", "1107", "choiceId", "CurValue")
    EDGE("1106", "785", "Call", "out") EDGE("1104", "1106", "Set", "OnCall") EDGE("1104", "1106", "Value", "ReturnVal");
static void *g_cv, *g_console; static int g_cv_last;
static void find_low(void)   /* the menu page normally loads long before the first sun shadow and has done this; without our row it is done here, once */
{
    static int asked; void *c; if (asked++) return;
    if ((c = console())) g_cv_ss = cvar_find(c, "r_ShadowsScreenSpace");
}
static void cvar_setup(void)   /* on the game's main thread, right before the menu page loads */
{
    void *c = console();
    if (!c) { LOG(log_s("console not found: no menu row")); return; }
    g_cv_ss = cvar_find(c, "r_ShadowsScreenSpace");
    if (!g_cv_ss) { LOG(log_s("console: r_ShadowsScreenSpace is missing")); return; }
    g_console = c;
    g_cv = cvar_int(c, CVAR, g_mode > 2 ? 2 : g_mode, "Far Contact Shadows mod: 0 Off (the game's own contact shadows), 1 Performance, 2 Quality");
    if (g_cv) g_cv_last = CVAR_INT(g_cv);
}
static int menu_ready(void) { if (!g_cv) cvar_setup(); return g_cv != NULL; }
static char *menu_rows(const char *src, SIZE_T n, SIZE_T *out) { return page_insert(src, n, out, MENU_ANCHOR, "Node Id=\"1100\"", ROW_NODES, ROW_CHAIN, ROW_EDGES); }
static void menu_told(int ok, const char *how) { LOG(log_s("graphics settings: "); log_s(ok ? "Contact Shadows row added (" : "row NOT added ("); log_s(how); log_s(ok ? ")" : "): choose the quality in KCDFarContactShadows.ini")); }
