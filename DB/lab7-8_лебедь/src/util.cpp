#include "util.h"
#include "resource.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cwchar>
#include <cwctype>
#include <cstdlib>
#include <cmath>

bool g_screenshotMode = false;
std::wstring g_screenshotDir;
std::wstring g_runtimeDirectory;

std::wstring Utf8ToWide(const std::string &text)
{
    if (text.empty())
        return std::wstring();
    int count = MultiByteToWideChar(CP_UTF8, 0, text.data(),
                                    static_cast<int>(text.size()), nullptr, 0);
    if (count <= 0)
        return std::wstring();
    std::wstring result(static_cast<size_t>(count), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), count);
    return result;
}

std::string WideToUtf8(const std::wstring &text)
{
    if (text.empty())
        return std::string();
    int count = WideCharToMultiByte(CP_UTF8, 0, text.data(),
                                    static_cast<int>(text.size()), nullptr, 0,
                                    nullptr, nullptr);
    if (count <= 0)
        return std::string();
    std::string result(static_cast<size_t>(count), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), count, nullptr, nullptr);
    return result;
}

std::wstring Format(const wchar_t *format, ...)
{
    wchar_t buffer[8192];
    va_list args;
    va_start(args, format);
    int length = std::vswprintf(buffer, sizeof(buffer) / sizeof(buffer[0]), format, args);
    va_end(args);
    if (length < 0)
        return std::wstring();
    return std::wstring(buffer, static_cast<size_t>(length));
}

std::wstring NowDate()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Format(L"%04d-%02d-%02d", st.wYear, st.wMonth, st.wDay);
}

std::wstring NowStamp()
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    return Format(L"%04d%02d%02d_%02d%02d%02d", st.wYear, st.wMonth, st.wDay,
                  st.wHour, st.wMinute, st.wSecond);
}

std::wstring AppDirectory()
{
    wchar_t path[MAX_PATH * 4];
    DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (length == 0)
        return L".";
    std::wstring result(path, length);
    size_t slash = result.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
        result.erase(slash);
    return result;
}

std::wstring AppPath()
{
    wchar_t path[MAX_PATH * 4];
    DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return std::wstring(path, length);
}

std::wstring JoinPath(const std::wstring &left, const std::wstring &right)
{
    if (left.empty())
        return right;
    if (right.empty())
        return left;
    wchar_t last = left.back();
    if (last == L'\\' || last == L'/')
        return left + right;
    return left + L"\\" + right;
}

bool FileExists(const std::wstring &path)
{
    DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirectoryExists(const std::wstring &path)
{
    DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool EnsureDirectory(const std::wstring &path)
{
    if (path.empty())
        return false;
    if (DirectoryExists(path))
        return true;

    std::wstring normalized = path;
    std::replace(normalized.begin(), normalized.end(), L'/', L'\\');

    size_t start = 0;
    if (normalized.size() >= 2 && normalized[1] == L':')
        start = 3;
    else if (normalized.rfind(L"\\\\", 0) == 0)
        start = 2;

    for (size_t i = start; i <= normalized.size(); ++i) {
        if (i == normalized.size() || normalized[i] == L'\\') {
            if (i == 0)
                continue;
            std::wstring part = normalized.substr(0, i);
            if (part.empty() || (part.size() == 2 && part[1] == L':'))
                continue;
            if (!DirectoryExists(part)) {
                if (!CreateDirectoryW(part.c_str(), nullptr) &&
                    GetLastError() != ERROR_ALREADY_EXISTS)
                    return false;
            }
        }
    }
    return DirectoryExists(path);
}

namespace {

struct EmbeddedDll {
    int resourceId;
    const wchar_t *fileName;
};

} // namespace

void ExtractBundledRuntime()
{
    if (!g_runtimeDirectory.empty())
        return;

    wchar_t basePath[MAX_PATH * 2] = {};
    DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", basePath,
                                           static_cast<DWORD>(std::size(basePath)));
    if (length == 0 || length >= std::size(basePath)) {
        wchar_t tempPath[MAX_PATH * 2] = {};
        DWORD tempLength = GetTempPathW(static_cast<DWORD>(std::size(tempPath)), tempPath);
        if (tempLength == 0)
            return;
        basePath[0] = L'\0';
        wcsncpy(basePath, tempPath, std::size(basePath) - 1);
    }

    std::wstring directory = JoinPath(basePath, L"TaxAdministration\\lab7-8\\runtime");
    if (!EnsureDirectory(directory))
        return;

    static const EmbeddedDll dlls[] = {
        {IDR_DLL_LIBPQ, L"libpq.dll"},
        {IDR_DLL_LIBSSL, L"libssl-3-x64.dll"},
        {IDR_DLL_LIBCRYPTO, L"libcrypto-3-x64.dll"},
        {IDR_DLL_LIBINTL, L"libintl-9.dll"},
        {IDR_DLL_LIBICONV, L"libiconv-2.dll"},
        {IDR_DLL_LIBWINPTHREAD, L"libwinpthread-1.dll"},
        {IDR_DLL_VCRUNTIME, L"vcruntime140.dll"},
        {IDR_DLL_VCRUNTIME1, L"vcruntime140_1.dll"},
    };

    HMODULE module = GetModuleHandleW(nullptr);
    bool libpqAvailable = false;
    for (const EmbeddedDll &dll : dlls) {
        HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(dll.resourceId),
                                       RT_RCDATA);
        if (!resource) {
            if (dll.resourceId == IDR_DLL_LIBPQ)
                return;
            continue;
        }
        DWORD size = SizeofResource(module, resource);
        HGLOBAL handle = LoadResource(module, resource);
        const void *data = handle ? LockResource(handle) : nullptr;
        if (!data)
            continue;

        std::wstring path = JoinPath(directory, dll.fileName);
        WIN32_FILE_ATTRIBUTE_DATA attributes{};
        bool present = GetFileAttributesExW(path.c_str(), GetFileExInfoStandard,
                                            &attributes) != 0;
        bool sameSize = present && attributes.nFileSizeHigh == 0 &&
                        attributes.nFileSizeLow == size;
        if (!sameSize) {
            HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                                      CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE)
                continue;
            const uint8_t *bytes = static_cast<const uint8_t *>(data);
            DWORD remaining = size;
            DWORD written = 0;
            bool ok = true;
            while (remaining > 0) {
                DWORD chunk = std::min<DWORD>(remaining, 1u << 20);
                if (!WriteFile(file, bytes, chunk, &written, nullptr) || written == 0) {
                    ok = false;
                    break;
                }
                bytes += written;
                remaining -= written;
            }
            CloseHandle(file);
            if (!ok)
                continue;
        }
        if (dll.resourceId == IDR_DLL_LIBPQ)
            libpqAvailable = true;
    }

    if (libpqAvailable)
        g_runtimeDirectory = directory;
}

std::wstring ReadIni(const std::wstring &file, const wchar_t *section,
                     const wchar_t *key, const std::wstring &fallback)
{
    wchar_t buffer[4096];
    GetPrivateProfileStringW(section, key, fallback.c_str(), buffer,
                             static_cast<DWORD>(std::size(buffer)), file.c_str());
    return std::wstring(buffer);
}

void WriteIni(const std::wstring &file, const wchar_t *section,
              const wchar_t *key, const std::wstring &value)
{
    WritePrivateProfileStringW(section, key, value.c_str(), file.c_str());
}

std::wstring Trim(const std::wstring &text)
{
    size_t begin = 0;
    while (begin < text.size() && std::iswspace(text[begin]))
        ++begin;
    size_t end = text.size();
    while (end > begin && std::iswspace(text[end - 1]))
        --end;
    return text.substr(begin, end - begin);
}

std::wstring Lower(const std::wstring &text)
{
    std::wstring result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return result;
}

bool IsNumeric(const std::wstring &text)
{
    std::wstring value = Trim(text);
    if (value.empty())
        return false;
    wchar_t *end = nullptr;
    std::wcstod(value.c_str(), &end);
    return end != value.c_str() && *end == L'\0';
}

bool IsValidDate(const std::wstring &text)
{
    int year = 0, month = 0, day = 0;
    wchar_t tail = 0;
    if (std::swscanf(text.c_str(), L"%4d-%2d-%2d%c", &year, &month, &day, &tail) != 3)
        return false;
    if (year < 1900 || year > 2200 || month < 1 || month > 12 || day < 1 || day > 31)
        return false;
    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(year);
    st.wMonth = static_cast<WORD>(month);
    st.wDay = static_cast<WORD>(day);
    FILETIME ft{};
    SYSTEMTIME check{};
    if (!SystemTimeToFileTime(&st, &ft) || !FileTimeToSystemTime(&ft, &check))
        return false;
    return check.wYear == st.wYear && check.wMonth == st.wMonth && check.wDay == st.wDay;
}

std::wstring FormatNumber(double value, int decimals)
{
    if (std::fabs(value) < 0.0000001)
        value = 0.0;
    wchar_t raw[128];
    std::swprintf(raw, std::size(raw), L"%.*f", decimals, value);
    std::wstring text(raw);
    bool negative = !text.empty() && text[0] == L'-';
    if (negative)
        text.erase(0, 1);

    size_t dot = text.find(L'.');
    std::wstring integer = dot == std::wstring::npos ? text : text.substr(0, dot);
    std::wstring fraction = dot == std::wstring::npos ? L"" : text.substr(dot + 1);

    std::wstring grouped;
    int counter = 0;
    for (size_t i = integer.size(); i-- > 0;) {
        grouped.insert(grouped.begin(), integer[i]);
        if (++counter % 3 == 0 && i > 0)
            grouped.insert(grouped.begin(), L' ');
    }
    std::wstring result = (negative ? L"-" : L"") + grouped;
    if (!fraction.empty())
        result += L"," + fraction;
    return result;
}

std::wstring FormatMoney(double value)
{
    return FormatNumber(value, 2);
}

std::wstring XmlEscape(const std::wstring &text)
{
    std::wstring result;
    result.reserve(text.size() + 16);
    for (wchar_t ch : text) {
        switch (ch) {
        case L'&': result += L"&amp;"; break;
        case L'<': result += L"&lt;"; break;
        case L'>': result += L"&gt;"; break;
        case L'"': result += L"&quot;"; break;
        case L'\'': result += L"&apos;"; break;
        case L'\r': break;
        case L'\n': result += L"&#10;"; break;
        default:
            if (ch >= 0x20 && ch != 0x7F)
                result += ch;
            break;
        }
    }
    return result;
}

std::wstring SanitizeFileName(const std::wstring &text)
{
    std::wstring result = text;
    for (wchar_t &ch : result) {
        if (std::wcschr(L"\\/:*?\"<>|", ch) != nullptr)
            ch = L'_';
    }
    result = Trim(result);
    if (result.empty())
        result = L"export";
    return Ellipsize(result, 80);
}

std::wstring Ellipsize(const std::wstring &text, size_t limit)
{
    if (text.size() <= limit)
        return text;
    if (limit <= 1)
        return text.substr(0, limit);
    return text.substr(0, limit - 1) + L"\u2026";
}

void ShowError(HWND parent, const std::wstring &title, const std::wstring &message)
{
    MessageBoxW(parent, message.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
}

void ShowInfo(HWND parent, const std::wstring &title, const std::wstring &message)
{
    MessageBoxW(parent, message.c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
}

bool AskYesNo(HWND parent, const std::wstring &title, const std::wstring &message)
{
    return MessageBoxW(parent, message.c_str(), title.c_str(),
                       MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

namespace {

#pragma pack(push, 1)
struct BmpFileHeader {
    uint16_t type;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offset;
};

struct BmpInfoHeader {
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bitCount;
    uint32_t compression;
    uint32_t imageSize;
    int32_t xPixelsPerMeter;
    int32_t yPixelsPerMeter;
    uint32_t colorsUsed;
    uint32_t colorsImportant;
};
#pragma pack(pop)

void AppendLE16(std::vector<uint8_t> &out, uint16_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
}

void AppendLE32(std::vector<uint8_t> &out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
}

bool WriteAll(HANDLE file, const void *data, DWORD size)
{
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    DWORD written = 0;
    while (size > 0) {
        if (!WriteFile(file, bytes, size, &written, nullptr))
            return false;
        bytes += written;
        size -= written;
    }
    return true;
}

} // namespace

bool CaptureWindowBmp(HWND window, const std::wstring &path)
{
    if (!window || !IsWindowVisible(window))
        return false;

    RECT rect;
    if (!GetWindowRect(window, &rect))
        return false;
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;
    if (width <= 0 || height <= 0)
        return false;

    HDC screen = GetDC(nullptr);
    if (!screen)
        return false;
    HDC memory = CreateCompatibleDC(screen);
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void *bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bitmap || !bits) {
        if (bitmap) DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return false;
    }
    HGDIOBJ old = SelectObject(memory, bitmap);
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
    UpdateWindow(window);
    // Окно приложения в режиме снимков развёрнуто и находится на переднем
    // плане, поэтому копируем его с экрана целиком вместе с дочерними
    // элементами. PrintWindow в Wine не отрисовывает STATIC/BUTTON.
    BOOL captured = BitBlt(memory, 0, 0, width, height, screen,
                           rect.left, rect.top, SRCCOPY);
    if (!captured)
        captured = PrintWindow(window, memory, 0);
    GdiFlush();

    const int rowBytes = width * 3;
    const int paddedRow = (rowBytes + 3) & ~3;
    const uint32_t imageSize = static_cast<uint32_t>(paddedRow) * static_cast<uint32_t>(height);

    std::vector<uint8_t> pixels(static_cast<size_t>(paddedRow) * height, 0);
    const uint8_t *source = static_cast<const uint8_t *>(bits);
    for (int y = 0; y < height; ++y) {
        uint8_t *dest = pixels.data() + static_cast<size_t>(height - 1 - y) * paddedRow;
        const uint8_t *src = source + static_cast<size_t>(y) * width * 4;
        for (int x = 0; x < width; ++x) {
            dest[x * 3 + 0] = src[x * 4 + 0];
            dest[x * 3 + 1] = src[x * 4 + 1];
            dest[x * 3 + 2] = src[x * 4 + 2];
        }
    }

    BmpFileHeader fileHeader{};
    fileHeader.type = 0x4D42;
    fileHeader.offset = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader);
    fileHeader.size = fileHeader.offset + imageSize;
    BmpInfoHeader infoHeader{};
    infoHeader.size = sizeof(BmpInfoHeader);
    infoHeader.width = width;
    infoHeader.height = height;
    infoHeader.planes = 1;
    infoHeader.bitCount = 24;
    infoHeader.imageSize = imageSize;

    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    bool ok = file != INVALID_HANDLE_VALUE;
    if (ok) {
        ok = WriteAll(file, &fileHeader, sizeof(fileHeader)) &&
             WriteAll(file, &infoHeader, sizeof(infoHeader)) &&
             WriteAll(file, pixels.data(), static_cast<DWORD>(pixels.size()));
        CloseHandle(file);
    }

    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    return ok && captured;
}
