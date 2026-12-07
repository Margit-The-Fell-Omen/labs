#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

std::wstring Utf8ToWide(const std::string &text);
std::string WideToUtf8(const std::wstring &text);
std::wstring Format(const wchar_t *format, ...);
std::wstring NowDate();
std::wstring NowStamp();
std::wstring AppDirectory();
std::wstring AppPath();
std::wstring JoinPath(const std::wstring &left, const std::wstring &right);
bool FileExists(const std::wstring &path);
bool DirectoryExists(const std::wstring &path);
bool EnsureDirectory(const std::wstring &path);
std::wstring ReadIni(const std::wstring &file, const wchar_t *section,
                     const wchar_t *key, const std::wstring &fallback);
void WriteIni(const std::wstring &file, const wchar_t *section,
              const wchar_t *key, const std::wstring &value);
std::wstring Trim(const std::wstring &text);
std::wstring Lower(const std::wstring &text);
bool IsNumeric(const std::wstring &text);
bool IsValidDate(const std::wstring &text);
std::wstring FormatNumber(double value, int decimals = 2);
std::wstring FormatMoney(double value);
std::wstring XmlEscape(const std::wstring &text);
std::wstring SanitizeFileName(const std::wstring &text);
std::wstring Ellipsize(const std::wstring &text, size_t limit);

void ShowError(HWND parent, const std::wstring &title, const std::wstring &message);
void ShowInfo(HWND parent, const std::wstring &title, const std::wstring &message);
bool AskYesNo(HWND parent, const std::wstring &title, const std::wstring &message);

extern bool g_screenshotMode;
extern std::wstring g_screenshotDir;
extern std::wstring g_runtimeDirectory;

// Распаковывает libpq.dll и зависимые DLL из ресурсов exe в кэш
// %LOCALAPPDATA%\TaxAdministration\lab7-8\runtime.
void ExtractBundledRuntime();

bool CaptureWindowBmp(HWND window, const std::wstring &path);
