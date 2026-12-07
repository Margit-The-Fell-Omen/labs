#include "app.h"
#include "dialogs.h"
#include "pages.h"
#include "selftest.h"
#include "util.h"

#include <commctrl.h>
#include <shellapi.h>

#include <cwchar>
#include <string>
#include <vector>

namespace {

void EnableDpiAwareness()
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using SetDpiContext = BOOL(WINAPI *)(HANDLE);
        auto setContext = reinterpret_cast<SetDpiContext>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (setContext && setContext(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))))
            return;
    }
    SetProcessDPIAware();
}

void InitControls()
{
    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES |
                     ICC_TREEVIEW_CLASSES | ICC_BAR_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);
}

bool WriteUtf8File(const std::wstring &path, const std::wstring &text)
{
    std::string utf8 = WideToUtf8(text);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    WriteFile(file, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
    CloseHandle(file);
    return true;
}

void LoadConfiguration(const std::wstring &path, ConnParams &params)
{
    if (!FileExists(path))
        return;
    params.host = ReadIni(path, L"postgres", L"host", params.host);
    params.port = ReadIni(path, L"postgres", L"port", params.port);
    params.database = ReadIni(path, L"postgres", L"database", params.database);
    params.user = ReadIni(path, L"postgres", L"user", params.user);
    params.password = ReadIni(path, L"postgres", L"password", params.password);
}

void SaveConfiguration(const std::wstring &path, const ConnParams &params)
{
    WriteIni(path, L"postgres", L"host", params.host);
    WriteIni(path, L"postgres", L"port", params.port);
    WriteIni(path, L"postgres", L"database", params.database);
    WriteIni(path, L"postgres", L"user", params.user);
    WriteIni(path, L"postgres", L"password", params.password);
}

bool ApplyArgument(const std::wstring &argument, ConnParams &params,
                   std::wstring &configPath, std::wstring &screenshotDir,
                   bool &selfTest, std::wstring &selfTestPath)
{
    auto valueAfter = [&](const wchar_t *prefix) -> std::wstring {
        size_t length = wcslen(prefix);
        if (argument.rfind(prefix, 0) == 0)
            return argument.substr(length);
        return std::wstring();
    };

    if (argument.rfind(L"--host=", 0) == 0) {
        params.host = valueAfter(L"--host=");
    } else if (argument.rfind(L"--port=", 0) == 0) {
        params.port = valueAfter(L"--port=");
    } else if (argument.rfind(L"--dbname=", 0) == 0) {
        params.database = valueAfter(L"--dbname=");
    } else if (argument.rfind(L"--user=", 0) == 0) {
        params.user = valueAfter(L"--user=");
    } else if (argument.rfind(L"--password=", 0) == 0) {
        params.password = valueAfter(L"--password=");
    } else if (argument.rfind(L"--config=", 0) == 0) {
        configPath = valueAfter(L"--config=");
    } else if (argument.rfind(L"--screenshots=", 0) == 0) {
        screenshotDir = valueAfter(L"--screenshots=");
        g_screenshotMode = true;
    } else if (argument == L"--self-test") {
        selfTest = true;
    } else if (argument.rfind(L"--self-test=", 0) == 0) {
        selfTest = true;
        selfTestPath = valueAfter(L"--self-test=");
    } else {
        return false;
    }
    return true;
}

int ConnectOrAsk(HWND parent, const std::wstring &configPath)
{
    try {
        g_database.connect(g_params);
        return 0;
    } catch (const DbError &error) {
        if (g_screenshotMode) {
            WriteUtf8File(JoinPath(AppDirectory(), L"startup_error.txt"),
                          L"Не удалось подключиться к PostgreSQL:\n" + DbErrorText(error));
            return 1;
        }
        MessageBoxW(parent,
                    (L"Не удалось подключиться к PostgreSQL:\n\n" + DbErrorText(error) +
                     L"\n\nБудет открыт диалог настройки подключения.").c_str(),
                    L"Ошибка подключения", MB_OK | MB_ICONERROR);
        ConnectionDialog dialog(parent, g_params);
        if (dialog.Show() != IDOK)
            return 1;
        g_params = dialog.Params();
        try {
            g_database.connect(g_params);
            SaveConfiguration(configPath, g_params);
            return 0;
        } catch (const DbError &retry) {
            MessageBoxW(parent, DbErrorText(retry).c_str(),
                        L"Ошибка подключения", MB_OK | MB_ICONERROR);
            return 1;
        }
    }
}

} // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int showCommand)
{
    g_instance = instance;
    EnableDpiAwareness();
    InitControls();
    srand(GetTickCount());

    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    g_configPath = JoinPath(AppDirectory(), L"taxadmin.ini");
    std::wstring screenshotDir;
    bool selfTest = false;
    std::wstring selfTestPath;

    // Сначала аргументы, затем ini (аргументы имеют приоритет).
    ConnParams commandLineParams;
    commandLineParams.host.clear();
    commandLineParams.port.clear();
    commandLineParams.database.clear();
    commandLineParams.user.clear();
    commandLineParams.password.clear();
    for (int i = 1; i < argc; ++i) {
        std::wstring argument = argv[i];
        ApplyArgument(argument, commandLineParams, g_configPath, screenshotDir,
                      selfTest, selfTestPath);
    }
    if (argv)
        LocalFree(argv);

    g_params = ConnParams();
    LoadConfiguration(g_configPath, g_params);
    if (!commandLineParams.host.empty()) g_params.host = commandLineParams.host;
    if (!commandLineParams.port.empty()) g_params.port = commandLineParams.port;
    if (!commandLineParams.database.empty()) g_params.database = commandLineParams.database;
    if (!commandLineParams.user.empty()) g_params.user = commandLineParams.user;
    if (!commandLineParams.password.empty()) g_params.password = commandLineParams.password;

    if (!screenshotDir.empty()) {
        g_screenshotDir = screenshotDir;
        g_screenshotMode = true;
    }

    ExtractBundledRuntime();

    bool visualsInitialized = false;
    if (!selfTest) {
        InitVisuals();
        visualsInitialized = true;
    }

    if (!selfTest && !g_screenshotMode) {
        int result = ConnectOrAsk(nullptr, g_configPath);
        if (result != 0) {
            if (visualsInitialized)
                FreeVisuals();
            return result;
        }
        if (!FileExists(g_configPath))
            SaveConfiguration(g_configPath, g_params);
    } else {
        try {
            g_database.connect(g_params);
        } catch (const DbError &error) {
            std::wstring message = L"Не удалось подключиться к PostgreSQL:\n" +
                                   DbErrorText(error);
            WriteUtf8File(JoinPath(AppDirectory(), L"startup_error.txt"), message);
            if (!g_screenshotMode)
                MessageBoxW(nullptr, message.c_str(), L"Ошибка подключения",
                            MB_OK | MB_ICONERROR);
            if (visualsInitialized)
                FreeVisuals();
            return 2;
        }
    }

    if (selfTest) {
        if (selfTestPath.empty())
            selfTestPath = JoinPath(AppDirectory(), L"selftest.txt");
        int result = RunSelfTest(selfTestPath);
        g_database.disconnect();
        return result;
    }

    if (!visualsInitialized)
        InitVisuals();
    MainWindow window(instance, g_configPath);
    if (!window.Create()) {
        FreeVisuals();
        return 3;
    }
    window.Show(g_screenshotMode ? SW_SHOWMAXIMIZED : showCommand);
    window.MessageLoop();
    g_database.disconnect();
    FreeVisuals();
    return 0;
}
