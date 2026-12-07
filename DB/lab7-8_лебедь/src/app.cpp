#include "app.h"
#include "util.h"

HINSTANCE g_instance = nullptr;
PgDatabase g_database;
ConnParams g_params;
std::wstring g_configPath;

HFONT g_fontBody = nullptr;
HFONT g_fontBold = nullptr;
HFONT g_fontTitle = nullptr;
HFONT g_fontSubtitle = nullptr;
HFONT g_fontSmall = nullptr;
HFONT g_fontMono = nullptr;
HFONT g_fontCard = nullptr;
HFONT g_fontCardLabel = nullptr;

HBRUSH g_brushWhite = nullptr;
HBRUSH g_brushPage = nullptr;
HBRUSH g_brushCard = nullptr;
HBRUSH g_brushAccent = nullptr;
HBRUSH g_brushBackground = nullptr;

COLORREF g_colorText = RGB(0x1F, 0x29, 0x37);
COLORREF g_colorMuted = RGB(0x6B, 0x72, 0x80);
COLORREF g_colorAccent = RGB(0x1D, 0x4E, 0xD8);
COLORREF g_colorGreen = RGB(0x04, 0x78, 0x57);
COLORREF g_colorRed = RGB(0xB9, 0x1C, 0x1C);
COLORREF g_colorAmber = RGB(0xB4, 0x53, 0x09);
COLORREF g_colorBorder = RGB(0xDC, 0xE3, 0xEC);

namespace {

HFONT CreateUiFont(int points, int weight, const wchar_t *face, bool italic = false)
{
    HDC dc = GetDC(nullptr);
    int height = -MulDiv(points, GetDeviceCaps(dc, LOGPIXELSY), 72);
    ReleaseDC(nullptr, dc);
    return CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE,
                       DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                       CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

} // namespace

void InitVisuals()
{
    g_fontBody = CreateUiFont(10, FW_NORMAL, L"Segoe UI");
    g_fontBold = CreateUiFont(10, FW_SEMIBOLD, L"Segoe UI");
    g_fontTitle = CreateUiFont(19, FW_SEMIBOLD, L"Segoe UI");
    g_fontSubtitle = CreateUiFont(10, FW_NORMAL, L"Segoe UI");
    g_fontSmall = CreateUiFont(9, FW_NORMAL, L"Segoe UI");
    g_fontMono = CreateUiFont(9, FW_NORMAL, L"Consolas");
    g_fontCard = CreateUiFont(21, FW_SEMIBOLD, L"Segoe UI");
    g_fontCardLabel = CreateUiFont(9, FW_SEMIBOLD, L"Segoe UI");

    g_brushWhite = CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));
    g_brushPage = CreateSolidBrush(RGB(0xF7, 0xF9, 0xFC));
    g_brushCard = CreateSolidBrush(RGB(0xEE, 0xF3, 0xFA));
    g_brushAccent = CreateSolidBrush(RGB(0x1D, 0x4E, 0xD8));
    g_brushBackground = CreateSolidBrush(RGB(0xE9, 0xED, 0xF3));
}

void FreeVisuals()
{
    for (HFONT *font : {&g_fontBody, &g_fontBold, &g_fontTitle, &g_fontSubtitle,
                        &g_fontSmall, &g_fontMono, &g_fontCard, &g_fontCardLabel}) {
        if (*font) { DeleteObject(*font); *font = nullptr; }
    }
    for (HBRUSH *brush : {&g_brushWhite, &g_brushPage, &g_brushCard,
                          &g_brushAccent, &g_brushBackground}) {
        if (*brush) { DeleteObject(*brush); *brush = nullptr; }
    }
}

void SetControlFont(HWND control, HFONT font)
{
    if (control)
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

std::wstring DbErrorText(const DbError &error)
{
    return Utf8ToWide(error.what());
}

void CenterWindowOnParent(HWND window, HWND parent)
{
    RECT windowRect, parentRect;
    GetWindowRect(window, &windowRect);
    int width = windowRect.right - windowRect.left;
    int height = windowRect.bottom - windowRect.top;
    int x = 0, y = 0;
    if (parent && GetWindowRect(parent, &parentRect)) {
        x = parentRect.left + ((parentRect.right - parentRect.left) - width) / 2;
        y = parentRect.top + ((parentRect.bottom - parentRect.top) - height) / 2;
    } else {
        HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{};
        info.cbSize = sizeof(info);
        if (GetMonitorInfoW(monitor, &info)) {
            x = info.rcWork.left + ((info.rcWork.right - info.rcWork.left) - width) / 2;
            y = info.rcWork.top + ((info.rcWork.bottom - info.rcWork.top) - height) / 2;
        }
    }
    SetWindowPos(window, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
