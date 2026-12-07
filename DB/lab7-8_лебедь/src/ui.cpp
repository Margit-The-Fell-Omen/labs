#include "ui.h"
#include "app.h"
#include "util.h"

#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>

#include <algorithm>
#include <cmath>

int UiScale(int value)
{
    HDC dc = GetDC(nullptr);
    int dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
    return MulDiv(value, dpi, 96);
}

HWND UiButton(HWND parent, const std::wstring &text, int id,
              int x, int y, int width, int height, bool defaultButton)
{
    DWORD style = WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                  (defaultButton ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON);
    HWND control = CreateWindowExW(0, L"BUTTON", text.c_str(), style,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_instance, nullptr);
    SetControlFont(control, g_fontBody);
    return control;
}

HWND UiStatic(HWND parent, const std::wstring &text, int id,
              int x, int y, int width, int height, HFONT font, DWORD style)
{
    HWND control = CreateWindowExW(0, L"STATIC", text.c_str(),
                                   WS_CHILD | WS_VISIBLE | style,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_instance, nullptr);
    SetControlFont(control, font ? font : g_fontBody);
    return control;
}

HWND UiEdit(HWND parent, const std::wstring &text, int id,
            int x, int y, int width, int height, DWORD style, bool password)
{
    DWORD flags = WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_LEFT | style;
    if (password)
        flags |= ES_PASSWORD;
    HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", text.c_str(), flags,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_instance, nullptr);
    SetControlFont(control, password ? g_fontBody : g_fontBody);
    return control;
}

HWND UiCombo(HWND parent, int id, int x, int y, int width, int height)
{
    HWND control = CreateWindowExW(0, L"COMBOBOX", L"",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                   CBS_DROPDOWNLIST | WS_VSCROLL,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_instance, nullptr);
    SetControlFont(control, g_fontBody);
    return control;
}

HWND UiListView(HWND parent, int id, int x, int y, int width, int height)
{
    HWND control = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                   WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                   LVS_REPORT | LVS_SHOWSELALWAYS,
                                   x, y, width, height, parent,
                                   reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                   g_instance, nullptr);
    SetControlFont(control, g_fontBody);
    SetWindowTheme(control, L"Explorer", nullptr);
    ListView_SetExtendedListViewStyle(
        control, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER |
                     LVS_EX_LABELTIP | LVS_EX_HEADERDRAGDROP);
    return control;
}

void UiAddColumn(HWND list, const std::wstring &text, int width, int format)
{
    int count = Header_GetItemCount(ListView_GetHeader(list));
    LVCOLUMNW column{};
    column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
    column.pszText = const_cast<wchar_t *>(text.c_str());
    column.cx = width;
    column.fmt = format;
    column.iSubItem = count;
    ListView_InsertColumn(list, count, &column);
}

void UiFillGrid(HWND list, const std::vector<std::vector<std::wstring>> &rows,
                const std::vector<std::vector<bool>> &nulls,
                const std::wstring &nullText)
{
    if (!list)
        return;
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(list);

    for (size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
        const auto &row = rows[rowIndex];
        std::wstring first = row.empty() ? L"" : row[0];
        if (rowIndex < nulls.size() && !nulls[rowIndex].empty() && nulls[rowIndex][0])
            first = nullText;
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = static_cast<int>(rowIndex);
        item.pszText = const_cast<wchar_t *>(first.c_str());
        int inserted = ListView_InsertItem(list, &item);
        for (size_t column = 1; column < row.size(); ++column) {
            std::wstring text = row[column];
            if (rowIndex < nulls.size() && column < nulls[rowIndex].size() &&
                nulls[rowIndex][column])
                text = nullText;
            ListView_SetItemText(list, inserted, static_cast<int>(column),
                                 const_cast<wchar_t *>(text.c_str()));
        }
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(list, nullptr, TRUE);
}

void UiFillResult(HWND list, const ResultSet &result, const std::wstring &nullText)
{
    std::vector<std::vector<std::wstring>> rows;
    rows.reserve(result.rows.size());
    for (const auto &source : result.rows) {
        std::vector<std::wstring> row;
        row.reserve(source.size());
        for (const auto &cell : source)
            row.push_back(Utf8ToWide(cell));
        rows.push_back(std::move(row));
    }
    UiFillGrid(list, rows, result.nulls, nullText);
}

void UiResizeColumns(HWND list, int maxWidth)
{
    if (!list)
        return;
    int count = Header_GetItemCount(ListView_GetHeader(list));
    int rows = std::min(ListView_GetItemCount(list), 120);
    HDC dc = GetDC(list);
    HFONT old = static_cast<HFONT>(SelectObject(dc, g_fontBody));
    for (int column = 0; column < count; ++column) {
        wchar_t header[512] = {};
        LVCOLUMNW info{};
        info.mask = LVCF_TEXT;
        info.pszText = header;
        info.cchTextMax = static_cast<int>(std::size(header));
        ListView_GetColumn(list, column, &info);
        SIZE size{};
        GetTextExtentPoint32W(dc, header, static_cast<int>(wcslen(header)), &size);
        int width = static_cast<int>(size.cx) + UiScale(32);
        for (int row = 0; row < rows; ++row) {
            wchar_t text[512] = {};
            ListView_GetItemText(list, row, column, text,
                                 static_cast<int>(std::size(text)));
            GetTextExtentPoint32W(dc, text, static_cast<int>(wcslen(text)), &size);
            width = std::max(width, static_cast<int>(size.cx) + UiScale(22));
        }
        width = std::max(width, UiScale(78));
        width = std::min(width, maxWidth);
        ListView_SetColumnWidth(list, column, width);
    }
    SelectObject(dc, old);
    ReleaseDC(list, dc);
}

bool UiSaveFileDialog(HWND owner, const std::wstring &title,
                      const std::wstring &defaultName, std::wstring &path)
{
    wchar_t buffer[MAX_PATH * 2] = {};
    std::wcsncpy(buffer, defaultName.c_str(), std::size(buffer) - 1);
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner;
    dialog.lpstrFilter = L"Книга Excel (*.xlsx)\0*.xlsx\0Все файлы (*.*)\0*.*\0";
    dialog.lpstrFile = buffer;
    dialog.nMaxFile = static_cast<DWORD>(std::size(buffer));
    dialog.lpstrTitle = title.c_str();
    dialog.lpstrDefExt = L"xlsx";
    dialog.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetSaveFileNameW(&dialog))
        return false;
    path = buffer;
    return true;
}

void UiDrawCard(HDC dc, const RECT &rect, const std::wstring &title,
                const std::wstring &value, COLORREF accent, COLORREF valueColor)
{
    HBRUSH cardBrush = CreateSolidBrush(RGB(0xF8, 0xFA, 0xFD));
    HPEN borderPen = CreatePen(PS_SOLID, 1, g_colorBorder);
    HGDIOBJ oldBrush = SelectObject(dc, cardBrush);
    HGDIOBJ oldPen = SelectObject(dc, borderPen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, 10, 10);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(borderPen);
    DeleteObject(cardBrush);

    RECT bar = rect;
    bar.right = bar.left + 5;
    bar.top += 10;
    bar.bottom -= 10;
    HBRUSH accentBrush = CreateSolidBrush(accent);
    oldBrush = SelectObject(dc, accentBrush);
    oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, bar.left, bar.top, bar.right + 3, bar.bottom, 4, 4);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(accentBrush);

    SetBkMode(dc, TRANSPARENT);
    RECT titleRect = rect;
    titleRect.left += 20;
    titleRect.top += 14;
    titleRect.right -= 14;
    titleRect.bottom = titleRect.top + 20;
    SelectObject(dc, g_fontCardLabel);
    SetTextColor(dc, g_colorMuted);
    DrawTextW(dc, title.c_str(), -1, &titleRect,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    RECT valueRect = rect;
    valueRect.left += 18;
    valueRect.top += 34;
    valueRect.right -= 12;
    valueRect.bottom -= 8;
    SelectObject(dc, g_fontCard);
    SetTextColor(dc, valueColor);
    DrawTextW(dc, value.c_str(), -1, &valueRect,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

SheetData UiResultToSheet(const std::wstring &name, const ResultSet &result)
{
    SheetData sheet;
    sheet.name = name;
    for (const auto &column : result.columns)
        sheet.headers.push_back(Utf8ToWide(column));
    for (const auto &source : result.rows) {
        std::vector<std::wstring> row;
        for (const auto &cell : source)
            row.push_back(Utf8ToWide(cell));
        sheet.rows.push_back(std::move(row));
    }
    sheet.nulls = result.nulls;
    if (sheet.headers.empty())
        sheet.headers.push_back(L"Результат");
    return sheet;
}

SheetData UiGridToSheet(const std::wstring &name,
                        const std::vector<std::wstring> &headers,
                        const std::vector<std::vector<std::wstring>> &rows,
                        const std::vector<std::vector<bool>> &nulls)
{
    SheetData sheet;
    sheet.name = name;
    sheet.headers = headers;
    sheet.rows = rows;
    sheet.nulls = nulls;
    return sheet;
}
