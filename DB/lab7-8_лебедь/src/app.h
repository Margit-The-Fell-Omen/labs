#pragma once

#include "db.h"

#include <windows.h>
#include <string>

extern HINSTANCE g_instance;
extern PgDatabase g_database;
extern ConnParams g_params;
extern std::wstring g_configPath;

extern HFONT g_fontBody;
extern HFONT g_fontBold;
extern HFONT g_fontTitle;
extern HFONT g_fontSubtitle;
extern HFONT g_fontSmall;
extern HFONT g_fontMono;
extern HFONT g_fontCard;
extern HFONT g_fontCardLabel;

extern HBRUSH g_brushWhite;
extern HBRUSH g_brushPage;
extern HBRUSH g_brushCard;
extern HBRUSH g_brushAccent;
extern HBRUSH g_brushBackground;

extern COLORREF g_colorText;
extern COLORREF g_colorMuted;
extern COLORREF g_colorAccent;
extern COLORREF g_colorGreen;
extern COLORREF g_colorRed;
extern COLORREF g_colorAmber;
extern COLORREF g_colorBorder;

void InitVisuals();
void FreeVisuals();
void SetControlFont(HWND control, HFONT font);
std::wstring DbErrorText(const DbError &error);
void CenterWindowOnParent(HWND window, HWND parent);
