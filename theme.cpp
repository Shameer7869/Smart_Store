#include "theme.h"
#include <string>

HBRUSH g_brushBg             = NULL;
HBRUSH g_brushSidebar        = NULL;
HBRUSH g_brushSidebarHover   = NULL;
HBRUSH g_brushSidebarActive  = NULL;
HBRUSH g_brushSurface        = NULL;
HBRUSH g_brushSurfaceAlt     = NULL;
HBRUSH g_brushCard           = NULL;
HBRUSH g_brushInput          = NULL;

HFONT g_fontTitle            = NULL;
HFONT g_fontHeading          = NULL;
HFONT g_fontBody             = NULL;
HFONT g_fontSmall            = NULL;
HFONT g_fontCardValue        = NULL;
HFONT g_fontMono             = NULL;

static HFONT MakeFont(int pt, bool bold, const wchar_t* face = L"Segoe UI") {
    LOGFONTW lf = {0};
    lf.lfHeight  = -MulDiv(pt, GetDeviceCaps(GetDC(NULL), LOGPIXELSY), 72);
    lf.lfWeight  = bold ? FW_BOLD : FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    wcscpy_s(lf.lfFaceName, face);
    return CreateFontIndirectW(&lf);
}

void InitTheme() {
    g_brushBg            = CreateSolidBrush(C_BG);
    g_brushSidebar       = CreateSolidBrush(C_SIDEBAR);
    g_brushSidebarHover  = CreateSolidBrush(C_SIDEBAR_HOVER);
    g_brushSidebarActive = CreateSolidBrush(C_SIDEBAR_ACTIVE);
    g_brushSurface       = CreateSolidBrush(C_SURFACE);
    g_brushSurfaceAlt    = CreateSolidBrush(C_SURFACE_ALT);
    g_brushCard          = CreateSolidBrush(C_CARD);
    g_brushInput         = CreateSolidBrush(C_INPUT_BG);

    g_fontTitle     = MakeFont(24, true);
    g_fontHeading   = MakeFont(13, true);
    g_fontBody      = MakeFont(10, false);
    g_fontSmall     = MakeFont(9,  false);
    g_fontCardValue = MakeFont(20, true);
    g_fontMono      = MakeFont(10, false, L"Consolas");
}

void FreeTheme() {
    if (g_brushBg)             DeleteObject(g_brushBg);
    if (g_brushSidebar)        DeleteObject(g_brushSidebar);
    if (g_brushSidebarHover)   DeleteObject(g_brushSidebarHover);
    if (g_brushSidebarActive)  DeleteObject(g_brushSidebarActive);
    if (g_brushSurface)        DeleteObject(g_brushSurface);
    if (g_brushSurfaceAlt)     DeleteObject(g_brushSurfaceAlt);
    if (g_brushCard)           DeleteObject(g_brushCard);
    if (g_brushInput)          DeleteObject(g_brushInput);

    if (g_fontTitle)     DeleteObject(g_fontTitle);
    if (g_fontHeading)   DeleteObject(g_fontHeading);
    if (g_fontBody)      DeleteObject(g_fontBody);
    if (g_fontSmall)     DeleteObject(g_fontSmall);
    if (g_fontCardValue) DeleteObject(g_fontCardValue);
    if (g_fontMono)      DeleteObject(g_fontMono);
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    if (len <= 0) return L"";
    std::wstring w(len - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], len);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, NULL, 0, NULL, NULL);
    if (len <= 0) return "";
    std::string s(len - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], len, NULL, NULL);
    return s;
}