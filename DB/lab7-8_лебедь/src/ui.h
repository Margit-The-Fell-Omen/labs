#pragma once

#include "db.h"
#include "xlsx.h"

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>

HWND UiButton(HWND parent, const std::wstring &text, int id,
              int x, int y, int width, int height, bool defaultButton = false);
HWND UiStatic(HWND parent, const std::wstring &text, int id,
              int x, int y, int width, int height, HFONT font = nullptr,
              DWORD style = SS_LEFT);
HWND UiEdit(HWND parent, const std::wstring &text, int id,
            int x, int y, int width, int height, DWORD style = ES_AUTOHSCROLL,
            bool password = false);
HWND UiCombo(HWND parent, int id, int x, int y, int width, int height);
HWND UiListView(HWND parent, int id, int x, int y, int width, int height);
void UiAddColumn(HWND list, const std::wstring &text, int width,
                 int format = LVCFMT_LEFT);
void UiFillResult(HWND list, const ResultSet &result, const std::wstring &nullText);
void UiFillGrid(HWND list, const std::vector<std::vector<std::wstring>> &rows,
                const std::vector<std::vector<bool>> &nulls,
                const std::wstring &nullText);
void UiResizeColumns(HWND list, int maxWidth = 340);
int UiScale(int value);
bool UiSaveFileDialog(HWND owner, const std::wstring &title,
                      const std::wstring &defaultName, std::wstring &path);
void UiDrawCard(HDC dc, const RECT &rect, const std::wstring &title,
                const std::wstring &value, COLORREF accent, COLORREF valueColor);
SheetData UiResultToSheet(const std::wstring &name, const ResultSet &result);
SheetData UiGridToSheet(const std::wstring &name,
                        const std::vector<std::wstring> &headers,
                        const std::vector<std::vector<std::wstring>> &rows,
                        const std::vector<std::vector<bool>> &nulls);
