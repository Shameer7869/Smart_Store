#pragma once
#include <windows.h>
#include <string>

// ==================== COLORS ====================
const COLORREF C_BG              = RGB(10, 11, 16);
const COLORREF C_SIDEBAR         = RGB(6, 7, 11);
const COLORREF C_SIDEBAR_HOVER   = RGB(20, 22, 32);
const COLORREF C_SIDEBAR_ACTIVE  = RGB(26, 30, 42);
const COLORREF C_SURFACE         = RGB(18, 20, 28);
const COLORREF C_SURFACE_ALT     = RGB(22, 24, 34);
const COLORREF C_CARD            = RGB(22, 24, 34);
const COLORREF C_CARD_HOVER      = RGB(30, 34, 48);
const COLORREF C_CARD_BORDER     = RGB(40, 44, 60);

const COLORREF C_TEXT            = RGB(240, 242, 250);
const COLORREF C_TEXT_DIM        = RGB(130, 135, 155);
const COLORREF C_TEXT_FAINT      = RGB(75, 80, 95);

const COLORREF C_ACCENT          = RGB(0, 200, 255);
const COLORREF C_ACCENT_DIM      = RGB(0, 120, 160);
const COLORREF C_SUCCESS         = RGB(0, 220, 130);
const COLORREF C_ERROR           = RGB(255, 70, 90);
const COLORREF C_WARNING         = RGB(255, 175, 55);

const COLORREF C_INPUT_BG        = RGB(14, 16, 24);
const COLORREF C_INPUT_BORDER    = RGB(45, 50, 68);

const COLORREF C_BTN_PRIMARY     = RGB(0, 80, 115);
const COLORREF C_BTN_PRIMARY_H   = RGB(0, 120, 165);
const COLORREF C_BTN_DANGER      = RGB(80, 22, 32);
const COLORREF C_BTN_DANGER_H    = RGB(130, 32, 46);
const COLORREF C_BTN_SUCCESS     = RGB(0, 65, 42);
const COLORREF C_BTN_SUCCESS_H   = RGB(0, 115, 75);
const COLORREF C_BTN_NEUTRAL     = RGB(35, 38, 52);
const COLORREF C_BTN_NEUTRAL_H   = RGB(55, 58, 75);

// ==================== GDI OBJECTS ====================
extern HBRUSH g_brushBg;
extern HBRUSH g_brushSidebar;
extern HBRUSH g_brushSidebarHover;
extern HBRUSH g_brushSidebarActive;
extern HBRUSH g_brushSurface;
extern HBRUSH g_brushSurfaceAlt;
extern HBRUSH g_brushCard;
extern HBRUSH g_brushInput;

extern HFONT g_fontTitle;      // 24pt bold — brand + page titles
extern HFONT g_fontHeading;    // 13pt bold — sidebar + headings
extern HFONT g_fontBody;       // 10pt regular
extern HFONT g_fontSmall;      // 9pt regular — labels, subtitles
extern HFONT g_fontCardValue;  // 20pt bold — dashboard card numbers
extern HFONT g_fontMono;       // 10pt Consolas — billing text

void InitTheme();
void FreeTheme();

std::wstring widen (const std::string& s);
std::string  narrow(const std::wstring& s);