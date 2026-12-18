/* vi:set ts=8 sts=4 sw=4 noet:
 *
 * gui_w32_dark.h — Native Windows 10/11 Explorer-style Light/Dark mode
 * for GVim title bar, menu bar, toolbar, tabline, and scrollbars.
 */
#ifndef GUI_W32_DARK_H
#define GUI_W32_DARK_H

#ifndef WM_UAHDRAWMENU
# define WM_UAHDRAWMENU         0x0091
#endif
#ifndef WM_UAHDRAWMENUITEM
# define WM_UAHDRAWMENUITEM     0x0092
#endif
#ifndef WM_UAHMEASUREMENUITEM
# define WM_UAHMEASUREMENUITEM  0x0094
#endif

typedef struct tagUAHMENU
{
    HMENU hmenu;
    HDC   hdc;
    DWORD dwFlags;
} UAHMENU;

typedef union tagUAHMENUITEMMETRICS
{
    struct { DWORD cx; DWORD cy; } rgsizeBar[2];
    struct { DWORD cx; DWORD cy; } rgsizePopup[4];
} UAHMENUITEMMETRICS;

typedef struct tagUAHMENUPOPUPMETRICS
{
    DWORD rgcx[4];
    DWORD fUpdateMaxWidths : 2;
} UAHMENUPOPUPMETRICS;

typedef struct tagUAHMENUITEM
{
    int iPosition;
    UAHMENUITEMMETRICS umim;
    UAHMENUPOPUPMETRICS umpm;
} UAHMENUITEM;

typedef struct tagUAHDRAWMENUITEM
{
    DRAWITEMSTRUCT dis;
    UAHMENU        um;
    UAHMENUITEM    umi;
} UAHDRAWMENUITEM;

/* Palette matching Windows 11 Dark File Explorer */
#define W32_DARK_BG          RGB(32, 32, 32)
#define W32_DARK_BG_HOVER    RGB(56, 56, 56)
#define W32_DARK_TEXT        RGB(240, 240, 240)
#define W32_DARK_TEXT_GRAY   RGB(140, 140, 140)
#define W32_DARK_BORDER      RGB(60, 60, 60)

static int    s_w32_dark_mode = FALSE;
static HBRUSH s_w32_dark_brush = NULL;
static HBRUSH s_w32_dark_hover_brush = NULL;
static HRESULT (WINAPI *pSetWindowTheme)(HWND, LPCWSTR, LPCWSTR) = NULL;
static int    (WINAPI *pShouldAppsUseDarkMode)(void) = NULL;

    static void
w32_dark_ensure_brushes(void)
{
    if (s_w32_dark_brush == NULL)
	s_w32_dark_brush = CreateSolidBrush(W32_DARK_BG);
    if (s_w32_dark_hover_brush == NULL)
	s_w32_dark_hover_brush = CreateSolidBrush(W32_DARK_BG_HOVER);
}

    static int
w32_dark_is_windows_dark(void)
{
    /* Query Windows Personalize registry key as the authoritative source */
    HKEY  hKey;
    DWORD value = 1;
    DWORD size = sizeof(value);

    if (pShouldAppsUseDarkMode != NULL)
	return pShouldAppsUseDarkMode() != 0;

    if (RegOpenKeyExW(HKEY_CURRENT_USER,
		L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
	RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, NULL,
		(LPBYTE)&value, &size);
	RegCloseKey(hKey);
	return value == 0;
    }
    return FALSE;
}

    static void
w32_dark_load_uxtheme(HINSTANCE hUxThemeLib)
{
    if (hUxThemeLib == NULL)
	return;
    pSetWindowTheme = (HRESULT (WINAPI *)(HWND, LPCWSTR, LPCWSTR))
	GetProcAddress(hUxThemeLib, "SetWindowTheme");
    /* Ordinal 132 = ShouldAppsUseDarkMode on Win10 1809+ / Win11 */
    pShouldAppsUseDarkMode = (int (WINAPI *)(void))
	GetProcAddress(hUxThemeLib, MAKEINTRESOURCE(132));
}

    static void
w32_dark_apply_controls(int dark)
{
    LPCWSTR theme = dark ? L"DarkMode_Explorer" : NULL;
    win_T  *wp;

    s_w32_dark_mode = dark;
    w32_dark_ensure_brushes();

    if (pSetWindowTheme == NULL)
	return;

    if (gui.bottom_sbar.id != NULL)
	pSetWindowTheme(gui.bottom_sbar.id, theme, NULL);

    FOR_ALL_WINDOWS(wp)
    {
	if (wp->w_scrollbars[SBAR_LEFT].id != NULL)
	    pSetWindowTheme(wp->w_scrollbars[SBAR_LEFT].id, theme, NULL);
	if (wp->w_scrollbars[SBAR_RIGHT].id != NULL)
	    pSetWindowTheme(wp->w_scrollbars[SBAR_RIGHT].id, theme, NULL);
    }

# ifdef FEAT_TOOLBAR
    if (s_toolbarhwnd != NULL)
    {
	pSetWindowTheme(s_toolbarhwnd, theme, NULL);
	InvalidateRect(s_toolbarhwnd, NULL, TRUE);
    }
# endif
# ifdef FEAT_GUI_TABLINE
    if (s_tabhwnd != NULL)
    {
	pSetWindowTheme(s_tabhwnd, theme, NULL);
	InvalidateRect(s_tabhwnd, NULL, TRUE);
    }
# endif
# ifdef FEAT_MENU
    if (s_hwnd != NULL)
	DrawMenuBar(s_hwnd);
# endif
}

    static BOOL
w32_dark_handle_menu_msg(HWND hwnd, UINT uMsg, LPARAM lParam, LRESULT *res)
{
    if (!s_w32_dark_mode)
	return FALSE;

    w32_dark_ensure_brushes();

    if (uMsg == WM_UAHDRAWMENU)
    {
	UAHMENU    *pUDM = (UAHMENU *)lParam;
	MENUBARINFO mbi;

	mbi.cbSize = sizeof(mbi);
	if (GetMenuBarInfo(hwnd, OBJID_MENU, 0, &mbi))
	{
	    RECT rcWindow;
	    GetWindowRect(hwnd, &rcWindow);
	    OffsetRect(&mbi.rcBar, -rcWindow.left, -rcWindow.top);
	    FillRect(pUDM->hdc, &mbi.rcBar, s_w32_dark_brush);
	    *res = 0;
	    return TRUE;
	}
    }
    else if (uMsg == WM_UAHDRAWMENUITEM)
    {
	UAHDRAWMENUITEM *pUDMI = (UAHDRAWMENUITEM *)lParam;
	WCHAR            buf[128] = {0};
	MENUITEMINFOW    mii;
	HBRUSH           bg;
	COLORREF         fg;

	mii.cbSize = sizeof(mii);
	mii.fMask = MIIM_STRING;
	mii.dwTypeData = buf;
	mii.cch = 127;
	GetMenuItemInfoW(pUDMI->um.hmenu, pUDMI->umi.iPosition, TRUE, &mii);

	if (pUDMI->dis.itemState & (ODS_HOTLIGHT | ODS_SELECTED))
	    bg = s_w32_dark_hover_brush;
	else
	    bg = s_w32_dark_brush;

	fg = (pUDMI->dis.itemState & (ODS_GRAYED | ODS_DISABLED))
	    ? W32_DARK_TEXT_GRAY : W32_DARK_TEXT;

	FillRect(pUDMI->dis.hDC, &pUDMI->dis.rcItem, bg);
	SetBkMode(pUDMI->dis.hDC, TRANSPARENT);
	SetTextColor(pUDMI->dis.hDC, fg);
	DrawTextW(pUDMI->dis.hDC, buf, -1, &pUDMI->dis.rcItem,
		DT_CENTER | DT_SINGLELINE | DT_VCENTER);
	*res = 0;
	return TRUE;
    }
    return FALSE;
}

# ifdef FEAT_TOOLBAR
    static BOOL
w32_dark_handle_toolbar_draw(NMHDR *hdr, LRESULT *res)
{
    LPNMTBCUSTOMDRAW lptbcd;

    if (!s_w32_dark_mode || hdr->code != NM_CUSTOMDRAW || hdr->hwndFrom != s_toolbarhwnd)
	return FALSE;

    w32_dark_ensure_brushes();
    lptbcd = (LPNMTBCUSTOMDRAW)hdr;

    if (lptbcd->nmcd.dwDrawStage == CDDS_PREPAINT)
    {
	FillRect(lptbcd->nmcd.hdc, &lptbcd->nmcd.rc, s_w32_dark_brush);
	*res = CDRF_NOTIFYITEMDRAW;
	return TRUE;
    }
    if (lptbcd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
    {
	lptbcd->clrBtnFace = W32_DARK_BG;
	lptbcd->clrHighlightHotTrack = W32_DARK_BG_HOVER;
	lptbcd->clrText = W32_DARK_TEXT;
	*res = TBCDRF_USECDCOLORS | CDRF_DODEFAULT;
	return TRUE;
    }
    return FALSE;
}
# endif

#endif /* GUI_W32_DARK_H */
