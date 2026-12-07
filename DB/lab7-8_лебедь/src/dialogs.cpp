#include "dialogs.h"
#include "util.h"

#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <string>
#include <vector>

namespace {

std::wstring ReadText(HWND control)
{
    int length = GetWindowTextLengthW(control);
    std::wstring text(static_cast<size_t>(length), L'\0');
    if (length > 0)
        GetWindowTextW(control, text.data(), length + 1);
    return text;
}

void AddLabel(HWND parent, const std::wstring &text, int x, int y, int width,
              int height = 20)
{
    UiStatic(parent, text, 0, x, y, width, height, g_fontSmall);
}

bool IsIdentifier(const std::wstring &text)
{
    if (text.empty() || text.size() > 63)
        return false;
    if (!(std::iswalpha(text[0]) || text[0] == L'_'))
        return false;
    for (wchar_t ch : text) {
        if (!(std::iswalnum(ch) || ch == L'_'))
            return false;
    }
    return true;
}

std::wstring TrimDecimal(const std::wstring &text)
{
    std::wstring value = Trim(text);
    value.erase(std::remove(value.begin(), value.end(), L' '), value.end());
    std::replace(value.begin(), value.end(), L',', L'.');
    return value;
}

double ParseMoney(const std::wstring &text)
{
    std::wstring value = TrimDecimal(text);
    if (value.empty())
        return 0.0;
    return std::wcstod(value.c_str(), nullptr);
}

} // namespace

// ---------------------------------------------------------------------------
// ModalDialog
// ---------------------------------------------------------------------------

ModalDialog::ModalDialog(HWND parent, const std::wstring &title, int width, int height,
                         std::wstring captureName)
    : parent_(parent), title_(title), captureName_(std::move(captureName)),
      width_(width), height_(height)
{
}

void ModalDialog::RegisterClass(HINSTANCE instance)
{
    static bool registered = false;
    if (registered)
        return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS;
    wc.lpfnWndProc = &ModalDialog::WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = L"TaxAdminModal";
    RegisterClassExW(&wc);
    registered = true;
}

INT_PTR ModalDialog::Show()
{
    RegisterClass(g_instance);
    hwnd_ = CreateWindowExW(WS_EX_CONTROLPARENT,
                            L"TaxAdminModal", title_.c_str(),
                            WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN |
                                WS_VISIBLE,
                            CW_USEDEFAULT, CW_USEDEFAULT, width_, height_,
                            parent_, nullptr, g_instance, this);
    if (!hwnd_)
        return 0;

    if (!OnCreate()) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return 0;
    }

    CenterWindowOnParent(hwnd_, parent_);
    if (parent_)
        EnableWindow(parent_, FALSE);
    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
    SetForegroundWindow(hwnd_);

    HWND first = GetNextDlgTabItem(hwnd_, nullptr, FALSE);
    if (first)
        SetFocus(first);

    if (g_screenshotMode && !captureName_.empty())
        SetTimer(hwnd_, 1, 750, nullptr);

    MSG message;
    while (!done_ && GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd_, &message)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (done_) {
        KillTimer(hwnd_, 1);
    }

    if (hwnd_ && IsWindow(hwnd_))
        DestroyWindow(hwnd_);
    hwnd_ = nullptr;
    if (parent_) {
        EnableWindow(parent_, TRUE);
        SetActiveWindow(parent_);
    }
    return result_;
}

void ModalDialog::Close(INT_PTR result)
{
    if (done_)
        return;
    done_ = true;
    result_ = result;
    if (hwnd_)
        PostMessageW(hwnd_, WM_APP + 1, 0, 0);
}

HBRUSH ModalDialog::OnCtlColor(HDC dc, HWND control, UINT message)
{
    (void)control;
    if (message == WM_CTLCOLORSTATIC) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, g_colorText);
        return reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    }
    if (message == WM_CTLCOLOREDIT || message == WM_CTLCOLORLISTBOX) {
        SetBkColor(dc, RGB(255, 255, 255));
        SetTextColor(dc, g_colorText);
        return g_brushWhite;
    }
    return nullptr;
}

LRESULT CALLBACK ModalDialog::WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    ModalDialog *dialog = reinterpret_cast<ModalDialog *>(
        GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW *create = reinterpret_cast<CREATESTRUCTW *>(lParam);
        dialog = static_cast<ModalDialog *>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(dialog));
        if (dialog)
            dialog->hwnd_ = window;
        return TRUE;
    }
    if (!dialog)
        return DefWindowProcW(window, message, wParam, lParam);

    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK) {
            if (dialog->OnOk())
                dialog->Close(IDOK);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            dialog->Close(IDCANCEL);
            return 0;
        }
        if (dialog->OnCommand(LOWORD(wParam), HIWORD(wParam)))
            return 0;
        break;
    case WM_CLOSE:
        if (dialog->OnClose())
            dialog->Close(IDCANCEL);
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) {
            dialog->Close(IDCANCEL);
            return 0;
        }
        if (wParam == VK_RETURN) {
            HWND focus = GetFocus();
            if (focus && (GetWindowLongW(focus, GWL_STYLE) & ES_MULTILINE))
                break;
            SendMessageW(window, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), 0);
            return 0;
        }
        break;
    case WM_TIMER:
        if (wParam == 1 && g_screenshotMode) {
            KillTimer(window, 1);
            if (!dialog->captureName_.empty())
                CaptureWindowBmp(window, JoinPath(g_screenshotDir, dialog->captureName_));
            dialog->Close(IDCANCEL);
            return 0;
        }
        break;
    case WM_SIZE:
        dialog->OnSize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_ERASEBKGND: {
        RECT rect;
        GetClientRect(window, &rect);
        FillRect(reinterpret_cast<HDC>(wParam), &rect,
                 GetSysColorBrush(COLOR_BTNFACE));
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT rect;
        GetClientRect(window, &rect);
        FillRect(dc, &rect, GetSysColorBrush(COLOR_BTNFACE));
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HBRUSH brush = dialog->OnCtlColor(reinterpret_cast<HDC>(wParam),
                                          reinterpret_cast<HWND>(lParam), message);
        if (brush)
            return reinterpret_cast<LRESULT>(brush);
        break;
    }
    case WM_APP + 1:
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// ---------------------------------------------------------------------------
// ConnectionDialog
// ---------------------------------------------------------------------------

ConnectionDialog::ConnectionDialog(HWND parent, const ConnParams &initial)
    : ModalDialog(parent, L"Подключение к PostgreSQL", 580, 440), params_(initial)
{
    SetCapturePath(L"00_connection.bmp");
}

bool ConnectionDialog::OnCreate()
{
    AddLabel(hwnd_, L"Хост:", 26, 33, 130);
    hostEdit_ = UiEdit(hwnd_, params_.host, IdHost, 170, 28, 370, 28);
    AddLabel(hwnd_, L"Порт:", 26, 72, 130);
    portEdit_ = UiEdit(hwnd_, params_.port, IdPort, 170, 67, 370, 28);
    AddLabel(hwnd_, L"База данных:", 26, 111, 130);
    databaseEdit_ = UiEdit(hwnd_, params_.database, IdDatabase, 170, 106, 370, 28);
    AddLabel(hwnd_, L"Пользователь:", 26, 150, 130);
    userEdit_ = UiEdit(hwnd_, params_.user, IdUser, 170, 145, 370, 28);
    AddLabel(hwnd_, L"Пароль:", 26, 189, 130);
    passwordEdit_ = UiEdit(hwnd_, params_.password, IdPassword, 170, 184, 370, 28,
                           ES_AUTOHSCROLL, true);

    UiButton(hwnd_, L"Проверить подключение", IdTest, 170, 235, 190, 32);
    UiButton(hwnd_, L"Отмена", IDCANCEL, 350, 350, 95, 32);
    UiButton(hwnd_, L"Подключиться", IDOK, 455, 350, 115, 32, true);

    UiStatic(hwnd_, L"Параметры сохраняются в taxadmin.ini рядом с программой.",
             0, 26, 290, 520, 40, g_fontSmall, SS_LEFT);
    return true;
}

bool ConnectionDialog::OnCommand(int id, int code)
{
    (void)code;
    if (id == IdTest) {
        ConnParams params;
        params.host = Trim(ReadText(hostEdit_));
        params.port = Trim(ReadText(portEdit_));
        params.database = Trim(ReadText(databaseEdit_));
        params.user = Trim(ReadText(userEdit_));
        params.password = ReadText(passwordEdit_);
        try {
            PgDatabase test;
            test.connect(params);
            ShowInfo(hwnd_, L"Подключение успешно",
                     L"Сервер: " + test.serverVersion() + L"\nБаза: " +
                         params.database);
            test.disconnect();
        } catch (const DbError &error) {
            ShowError(hwnd_, L"Ошибка подключения", DbErrorText(error));
        }
        return true;
    }
    return false;
}

bool ConnectionDialog::OnOk()
{
    params_.host = Trim(ReadText(hostEdit_));
    params_.port = Trim(ReadText(portEdit_));
    params_.database = Trim(ReadText(databaseEdit_));
    params_.user = Trim(ReadText(userEdit_));
    params_.password = ReadText(passwordEdit_);
    if (params_.host.empty() || params_.database.empty() || params_.user.empty()) {
        ShowError(hwnd_, L"Проверка данных",
                  L"Хост, имя базы данных и пользователь должны быть заполнены.");
        return false;
    }
    if (!IsNumeric(params_.port) || std::wcstol(params_.port.c_str(), nullptr, 10) <= 0 ||
        std::wcstol(params_.port.c_str(), nullptr, 10) > 65535) {
        ShowError(hwnd_, L"Проверка данных", L"Порт должен быть числом от 1 до 65535.");
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// RecordDialog
// ---------------------------------------------------------------------------

RecordDialog::RecordDialog(HWND parent, const TableSchema &schema,
                           const RecordValues &initial, bool editing,
                           std::wstring captureName)
    : ModalDialog(parent, editing ? L"Редактирование записи" : L"Новая запись",
                  790, 420, std::move(captureName)),
      schema_(schema), values_(initial), editing_(editing)
{
    int contentHeight = 80;
    for (const auto &column : schema.columns)
        contentHeight += IsLongText(column) ? 60 : 34;
    height_ = std::min(780, contentHeight + 94);
    if (height_ < 360)
        height_ = 360;
    rowHeight_ = 34;
}

bool RecordDialog::IsLongText(const ColumnInfo &column) const
{
    return column.dataType.find(L"text") != std::wstring::npos ||
           column.name == L"comment" || column.name == L"income_details" ||
           column.name == L"address";
}

bool RecordDialog::IsNumericType(const ColumnInfo &column) const
{
    return column.dataType.find(L"numeric") != std::wstring::npos ||
           column.dataType.find(L"integer") != std::wstring::npos ||
           column.dataType.find(L"bigint") != std::wstring::npos ||
           column.dataType.find(L"smallint") != std::wstring::npos ||
           column.dataType.find(L"double") != std::wstring::npos ||
           column.dataType.find(L"real") != std::wstring::npos;
}

bool RecordDialog::OnCreate()
{
    std::wstring title = editing_ ? L"Редактирование записи — "
                                  : L"Новая запись — ";
    title += schema_.table.title;
    SetWindowTextW(hwnd_, title.c_str());
    UiStatic(hwnd_, schema_.table.title, 0, 24, 16, 600, 26, g_fontTitle);
    UiStatic(hwnd_, editing_ ? L"Измените значения полей и нажмите «Сохранить»."
                             : L"Заполните значения полей и нажмите «Сохранить».",
             0, 24, 48, 720, 20, g_fontSmall);

    int y = firstRowY_;
    for (size_t i = 0; i < schema_.columns.size(); ++i) {
        const ColumnInfo &column = schema_.columns[i];
        std::wstring label = column.label;
        if (!column.nullable)
            label += L" *";
        AddLabel(hwnd_, label, 24, y + 4, 200);
        if (column.name != column.label) {
            AddLabel(hwnd_, column.name + L" · " + column.dataType, 24, y + 20,
                     200, 18);
        }

        bool disabled = (column.autoIncrement && !editing_) ||
                        (column.primaryKey && editing_);
        DWORD style = ES_AUTOHSCROLL;
        int editHeight = 26;
        if (IsLongText(column)) {
            style = ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL;
            editHeight = 50;
        }
        std::wstring text = i < values_.values.size() ? values_.values[i] : L"";
        if (column.autoIncrement && !editing_ && text.empty())
            text = L"(авто)";
        HWND edit = UiEdit(hwnd_, text, 0, 234, y, 398, editHeight, style);
        if (disabled)
            EnableWindow(edit, FALSE);
        edits_.push_back(edit);

        HWND check = CreateWindowExW(0, L"BUTTON", L"NULL",
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                     646, y + 3, 80, 22, hwnd_, nullptr, g_instance, nullptr);
        SetControlFont(check, g_fontSmall);
        if (i < values_.nulls.size() && values_.nulls[i])
            SendMessageW(check, BM_SETCHECK, BST_CHECKED, 0);
        if (disabled)
            EnableWindow(check, FALSE);
        nullChecks_.push_back(check);

        y += IsLongText(column) ? 60 : 34;
    }

    int footerY = height_ - 58;
    UiButton(hwnd_, L"Отмена", IDCANCEL, width_ - 210, footerY, 90, 32);
    UiButton(hwnd_, L"Сохранить", IDOK, width_ - 110, footerY, 90, 32, true);
    return true;
}

bool RecordDialog::OnCommand(int id, int code)
{
    (void)id;
    (void)code;
    return false;
}

bool RecordDialog::OnOk()
{
    values_.values.resize(schema_.columns.size());
    values_.nulls.assign(schema_.columns.size(), false);
    for (size_t i = 0; i < schema_.columns.size(); ++i) {
        const ColumnInfo &column = schema_.columns[i];
        if ((column.autoIncrement && !editing_) || (column.primaryKey && editing_)) {
            // Значение такого поля не участвует в INSERT/UPDATE: для новой
            // записи его формирует sequence, для существующей — WHERE по PK.
            values_.nulls[i] = true;
            values_.values[i].clear();
            continue;
        }
        bool isNull = SendMessageW(nullChecks_[i], BM_GETCHECK, 0, 0) == BST_CHECKED;
        std::wstring text = ReadText(edits_[i]);
        if (!isNull && text.empty()) {
            bool textual = column.dataType.find(L"text") != std::wstring::npos ||
                           column.dataType.find(L"character") != std::wstring::npos ||
                           column.dataType.find(L"varchar") != std::wstring::npos;
            if (!textual)
                isNull = true;
        }
        if (!isNull && column.dataType == L"date" && !IsValidDate(text)) {
            ShowError(hwnd_, L"Проверка данных",
                      L"Поле «" + column.label + L"» должно содержать дату в формате ГГГГ-ММ-ДД.");
            SetFocus(edits_[i]);
            return false;
        }
        if (!isNull && IsNumericType(column) && !IsNumeric(text)) {
            ShowError(hwnd_, L"Проверка данных",
                      L"Поле «" + column.label + L"» должно содержать число.");
            SetFocus(edits_[i]);
            return false;
        }
        if (isNull && !column.nullable) {
            ShowError(hwnd_, L"Проверка данных",
                      L"Поле «" + column.label + L"» не может быть NULL.");
            SetFocus(edits_[i]);
            return false;
        }
        values_.nulls[i] = isNull;
        values_.values[i] = isNull ? std::wstring() : text;
    }
    return true;
}

// ---------------------------------------------------------------------------
// FieldDialog
// ---------------------------------------------------------------------------

FieldDialog::FieldDialog(HWND parent, const TableSchema &schema, int mode,
                         std::wstring captureName)
    : ModalDialog(parent,
                  mode == Add ? L"Добавление поля"
                              : (mode == Rename ? L"Переименование поля"
                                                : L"Удаление поля"),
                  560, 330),
      schema_(schema), mode_(mode)
{
    SetCapturePath(std::move(captureName));
}

bool FieldDialog::OnCreate()
{
    std::wstring table = schema_.table.schema + L"." + schema_.table.name;
    UiStatic(hwnd_, mode_ == Add ? L"Добавить поле" :
                         (mode_ == Rename ? L"Переименовать поле" : L"Удалить поле"),
             0, 24, 18, 500, 28, g_fontTitle);
    UiStatic(hwnd_, table, 0, 24, 50, 500, 20, g_fontSmall);

    if (mode_ == Add) {
        AddLabel(hwnd_, L"Имя поля:", 24, 90, 160);
        nameEdit_ = UiEdit(hwnd_, L"", IdName, 190, 85, 330, 28);
        AddLabel(hwnd_, L"Тип данных:", 24, 132, 160);
        typeCombo_ = UiCombo(hwnd_, IdType, 190, 127, 330, 240);
        for (const wchar_t *type : {L"VARCHAR(255)", L"TEXT", L"INTEGER", L"BIGINT",
                                    L"NUMERIC(15,2)", L"DATE", L"BOOLEAN", L"TIMESTAMP"})
            SendMessageW(typeCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(type));
        SendMessageW(typeCombo_, CB_SETCURSEL, 0, 0);
        UiStatic(hwnd_, L"Новое поле будет добавлено в конец таблицы. "
                        L"Для существующих строк значение будет NULL.",
                 0, 24, 176, 500, 40, g_fontSmall);
    } else {
        AddLabel(hwnd_, mode_ == Rename ? L"Текущее поле:" : L"Поле:", 24, 90, 160);
        oldCombo_ = UiCombo(hwnd_, IdOld, 190, 85, 330, 260);
        for (size_t i = 0; i < schema_.columns.size(); ++i) {
            int index = static_cast<int>(SendMessageW(
                oldCombo_, CB_ADDSTRING, 0,
                reinterpret_cast<LPARAM>(schema_.columns[i].name.c_str())));
            SendMessageW(oldCombo_, CB_SETITEMDATA, index, static_cast<LPARAM>(i));
        }
        SendMessageW(oldCombo_, CB_SETCURSEL, 0, 0);
        if (mode_ == Rename) {
            AddLabel(hwnd_, L"Новое имя:", 24, 132, 160);
            nameEdit_ = UiEdit(hwnd_, L"", IdName, 190, 127, 330, 28);
        } else {
            UiStatic(hwnd_, L"Внимание: удаление столбца необратимо. "
                            L"PostgreSQL не позволит удалить поле, если от него "
                            L"зависят ограничения.",
                     0, 24, 132, 500, 54, g_fontSmall, SS_LEFT);
        }
    }

    std::wstring okText = mode_ == Add ? L"Добавить" :
                          (mode_ == Rename ? L"Переименовать" : L"Удалить");
    UiButton(hwnd_, L"Отмена", IDCANCEL, width_ - 270, 255, 100, 32);
    UiButton(hwnd_, okText, IDOK, width_ - 160, 255, 135, 32, true);
    return true;
}

bool FieldDialog::OnCommand(int id, int code)
{
    (void)id;
    (void)code;
    return false;
}

bool FieldDialog::OnOk()
{
    if (mode_ == Add) {
        name_ = Trim(ReadText(nameEdit_));
        if (!IsIdentifier(name_)) {
            ShowError(hwnd_, L"Проверка имени",
                      L"Имя поля должно начинаться с буквы или «_» и содержать "
                      L"только буквы, цифры и «_» (до 63 символов).");
            SetFocus(nameEdit_);
            return false;
        }
        int selection = static_cast<int>(SendMessageW(typeCombo_, CB_GETCURSEL, 0, 0));
        if (selection < 0) {
            ShowError(hwnd_, L"Проверка типа", L"Выберите тип данных.");
            return false;
        }
        wchar_t type[128] = {};
        SendMessageW(typeCombo_, CB_GETLBTEXT, selection, reinterpret_cast<LPARAM>(type));
        type_ = type;
        return true;
    }

    int selection = static_cast<int>(SendMessageW(oldCombo_, CB_GETCURSEL, 0, 0));
    if (selection < 0) {
        ShowError(hwnd_, L"Выбор поля", L"Выберите поле.");
        return false;
    }
    wchar_t oldName[256] = {};
    SendMessageW(oldCombo_, CB_GETLBTEXT, selection, reinterpret_cast<LPARAM>(oldName));
    oldName_ = oldName;

    if (mode_ == Rename) {
        name_ = Trim(ReadText(nameEdit_));
        if (!IsIdentifier(name_)) {
            ShowError(hwnd_, L"Проверка имени",
                      L"Имя поля должно начинаться с буквы или «_» и содержать "
                      L"только буквы, цифры и «_».");
            SetFocus(nameEdit_);
            return false;
        }
    } else {
        name_ = oldName_;
    }
    return true;
}

// ---------------------------------------------------------------------------
// PaymentDialog
// ---------------------------------------------------------------------------

PaymentDialog::PaymentDialog(HWND parent, std::wstring captureName)
    : ModalDialog(parent, L"Регистрация платежа", 640, 530, std::move(captureName))
{
}

bool PaymentDialog::OnCreate()
{
    try {
        summary_ = LoadDebtSummary(g_database);
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка бизнес-логики", DbErrorText(error));
        return false;
    }

    UiStatic(hwnd_, L"Регистрация платежа", 0, 24, 18, 500, 28, g_fontTitle);
    UiStatic(hwnd_, L"Платёж автоматически распределяется по непогашенным начислениям "
                    L"(в порядке даты начисления).",
             0, 24, 50, 590, 20, g_fontSmall);

    AddLabel(hwnd_, L"Налогоплательщик:", 24, 94, 180);
    taxpayerCombo_ = UiCombo(hwnd_, IdTaxpayer, 210, 88, 400, 300);
    for (const DebtorRow &row : summary_.rows) {
        std::wstring text = std::to_wstring(row.id) + L" · " + row.name;
        int index = static_cast<int>(SendMessageW(
            taxpayerCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text.c_str())));
        SendMessageW(taxpayerCombo_, CB_SETITEMDATA, index, static_cast<LPARAM>(row.id));
    }
    if (SendMessageW(taxpayerCombo_, CB_GETCOUNT, 0, 0) > 0)
        SendMessageW(taxpayerCombo_, CB_SETCURSEL, 0, 0);

    AddLabel(hwnd_, L"Дата платежа:", 24, 134, 180);
    dateEdit_ = UiEdit(hwnd_, NowDate(), IdDate, 210, 128, 150, 28);
    AddLabel(hwnd_, L"Сумма:", 24, 174, 100);
    amountEdit_ = UiEdit(hwnd_, L"", IdAmount, 210, 168, 150, 28);
    AddLabel(hwnd_, L"Валюта:", 380, 174, 70);
    currencyCombo_ = UiCombo(hwnd_, IdCurrency, 450, 168, 90, 150);
    for (const wchar_t *currency : {L"BYN", L"USD", L"EUR"})
        SendMessageW(currencyCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(currency));
    SendMessageW(currencyCombo_, CB_SETCURSEL, 0, 0);

    AddLabel(hwnd_, L"Комментарий:", 24, 214, 180);
    commentEdit_ = UiEdit(hwnd_, L"", IdComment, 210, 208, 400, 28);

    infoLabel_ = UiStatic(hwnd_, L"", IdInfo, 24, 256, 590, 90, g_fontBody, SS_LEFT);

    UiButton(hwnd_, L"Отмена", IDCANCEL, width_ - 290, 458, 100, 32);
    UiButton(hwnd_, L"Зарегистрировать", IDOK, width_ - 180, 458, 155, 32, true);

    UpdateInfo();
    return true;
}

void PaymentDialog::UpdateInfo()
{
    long long id = SelectedTaxpayer();
    const DebtorRow *selected = nullptr;
    for (const DebtorRow &row : summary_.rows) {
        if (row.id == id) {
            selected = &row;
            break;
        }
    }
    if (!selected) {
        SetWindowTextW(infoLabel_, L"Выберите налогоплательщика.");
        return;
    }
    std::wstring text =
        L"Начислено: " + FormatMoney(selected->accrued) +
        L"     Оплачено: " + FormatMoney(selected->paid) + L"\n"
        L"Распределено: " + FormatMoney(selected->distributed) +
        L"     Задолженность: " + FormatMoney(selected->debt) + L"\n"
        L"Нераспределённый платёж: " + FormatMoney(selected->unallocated);
    SetWindowTextW(infoLabel_, text.c_str());

    wchar_t amountBuffer[64] = {};
    GetWindowTextW(amountEdit_, amountBuffer, static_cast<int>(std::size(amountBuffer)));
    if (Trim(amountBuffer).empty() && selected->debt > 0.004) {
        wchar_t value[64];
        std::swprintf(value, std::size(value), L"%.2f", selected->debt);
        SetWindowTextW(amountEdit_, value);
    }
}

long long PaymentDialog::SelectedTaxpayer() const
{
    int selection = static_cast<int>(SendMessageW(taxpayerCombo_, CB_GETCURSEL, 0, 0));
    if (selection < 0)
        return 0;
    return static_cast<long long>(SendMessageW(taxpayerCombo_, CB_GETITEMDATA, selection, 0));
}

bool PaymentDialog::OnCommand(int id, int code)
{
    if (id == IdTaxpayer && code == CBN_SELCHANGE) {
        UpdateInfo();
        return true;
    }
    if (id == IdTaxpayer && code == CBN_DROPDOWN) {
        return false;
    }
    return false;
}

bool PaymentDialog::OnOk()
{
    long long taxpayerId = SelectedTaxpayer();
    if (taxpayerId <= 0) {
        ShowError(hwnd_, L"Проверка данных", L"Выберите налогоплательщика.");
        return false;
    }
    std::wstring date = Trim(ReadText(dateEdit_));
    if (!IsValidDate(date)) {
        ShowError(hwnd_, L"Проверка данных",
                  L"Дата платежа должна быть в формате ГГГГ-ММ-ДД.");
        SetFocus(dateEdit_);
        return false;
    }
    double amount = ParseMoney(ReadText(amountEdit_));
    if (amount <= 0.0) {
        ShowError(hwnd_, L"Проверка данных", L"Сумма платежа должна быть больше нуля.");
        SetFocus(amountEdit_);
        return false;
    }
    int currencyIndex = static_cast<int>(SendMessageW(currencyCombo_, CB_GETCURSEL, 0, 0));
    wchar_t currency[8] = L"BYN";
    if (currencyIndex >= 0)
        SendMessageW(currencyCombo_, CB_GETLBTEXT, currencyIndex,
                     reinterpret_cast<LPARAM>(currency));
    std::wstring comment = Trim(ReadText(commentEdit_));

    try {
        result_ = RegisterPayment(g_database, taxpayerId, date, amount, currency, comment);
        return true;
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка регистрации платежа", DbErrorText(error));
        return false;
    }
}

// ---------------------------------------------------------------------------
// AssessmentDialog
// ---------------------------------------------------------------------------

AssessmentDialog::AssessmentDialog(HWND parent, std::wstring captureName)
    : ModalDialog(parent, L"Начисление налога", 680, 430, std::move(captureName))
{
}

bool AssessmentDialog::OnCreate()
{
    try {
        returns_ = LoadReturnOptions(g_database);
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка бизнес-логики", DbErrorText(error));
        return false;
    }

    UiStatic(hwnd_, L"Начисление налога", 0, 24, 18, 500, 28, g_fontTitle);
    UiStatic(hwnd_, L"Сумма рассчитывается по ставке: прибыль — 18 %, НДС — 20 %, УСН — 6 %.",
             0, 24, 50, 620, 20, g_fontSmall);

    AddLabel(hwnd_, L"Декларация:", 24, 94, 170);
    returnCombo_ = UiCombo(hwnd_, IdReturn, 200, 88, 450, 300);
    for (const ReturnOption &option : returns_) {
        wchar_t buffer[512];
        std::swprintf(buffer, std::size(buffer), L"#%lld · %ls · %.2f BYN · %ls",
                      option.id, option.taxpayer.c_str(), option.totalAmount,
                      option.status.c_str());
        int index = static_cast<int>(SendMessageW(
            returnCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(buffer)));
        SendMessageW(returnCombo_, CB_SETITEMDATA, index, static_cast<LPARAM>(option.id));
    }
    if (SendMessageW(returnCombo_, CB_GETCOUNT, 0, 0) > 0)
        SendMessageW(returnCombo_, CB_SETCURSEL, 0, 0);

    AddLabel(hwnd_, L"Вид налога:", 24, 134, 170);
    taxCombo_ = UiCombo(hwnd_, IdTax, 200, 128, 260, 180);
    const auto &rates = TaxRates();
    for (size_t i = 0; i < rates.size(); ++i) {
        int index = static_cast<int>(SendMessageW(
            taxCombo_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(rates[i].name.c_str())));
        SendMessageW(taxCombo_, CB_SETITEMDATA, index, static_cast<LPARAM>(i));
    }
    SendMessageW(taxCombo_, CB_SETCURSEL, 0, 0);

    AddLabel(hwnd_, L"Дата начисления:", 24, 174, 170);
    dateEdit_ = UiEdit(hwnd_, NowDate(), IdDate, 200, 168, 150, 28);

    previewLabel_ = UiStatic(hwnd_, L"", IdPreview, 24, 220, 620, 80, g_fontBold,
                             SS_LEFT);

    UiButton(hwnd_, L"Отмена", IDCANCEL, width_ - 230, 355, 95, 32);
    UiButton(hwnd_, L"Начислить", IDOK, width_ - 125, 355, 100, 32, true);

    UpdatePreview();
    return true;
}

void AssessmentDialog::UpdatePreview()
{
    long long returnId = SelectedReturn();
    int rateIndex = SelectedRate();
    const ReturnOption *selected = nullptr;
    for (const ReturnOption &option : returns_) {
        if (option.id == returnId) {
            selected = &option;
            break;
        }
    }
    if (!selected || rateIndex < 0) {
        SetWindowTextW(previewLabel_, L"Выберите декларацию и вид налога.");
        return;
    }
    const TaxRate &rate = TaxRates()[static_cast<size_t>(rateIndex)];
    double amount = std::round(selected->totalAmount * rate.percent) / 100.0;
    std::wstring text = L"Сумма декларации: " + FormatMoney(selected->totalAmount) +
                        L"\nСтавка: " + FormatNumber(rate.percent, 0) + L" %\n" +
                        L"К начислению: " + FormatMoney(amount) + L" BYN";
    SetWindowTextW(previewLabel_, text.c_str());
}

long long AssessmentDialog::SelectedReturn() const
{
    int selection = static_cast<int>(SendMessageW(returnCombo_, CB_GETCURSEL, 0, 0));
    if (selection < 0)
        return 0;
    return static_cast<long long>(SendMessageW(returnCombo_, CB_GETITEMDATA, selection, 0));
}

int AssessmentDialog::SelectedRate() const
{
    int selection = static_cast<int>(SendMessageW(taxCombo_, CB_GETCURSEL, 0, 0));
    if (selection < 0)
        return -1;
    return static_cast<int>(SendMessageW(taxCombo_, CB_GETITEMDATA, selection, 0));
}

bool AssessmentDialog::OnCommand(int id, int code)
{
    if ((id == IdReturn || id == IdTax) && code == CBN_SELCHANGE) {
        UpdatePreview();
        return true;
    }
    return false;
}

bool AssessmentDialog::OnOk()
{
    long long returnId = SelectedReturn();
    int rateIndex = SelectedRate();
    if (returnId <= 0 || rateIndex < 0) {
        ShowError(hwnd_, L"Проверка данных", L"Выберите декларацию и вид налога.");
        return false;
    }
    std::wstring date = Trim(ReadText(dateEdit_));
    if (!IsValidDate(date)) {
        ShowError(hwnd_, L"Проверка данных",
                  L"Дата начисления должна быть в формате ГГГГ-ММ-ДД.");
        SetFocus(dateEdit_);
        return false;
    }
    try {
        result_ = CreateAssessment(g_database, returnId,
                                   TaxRates()[static_cast<size_t>(rateIndex)], date);
        return true;
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка начисления", DbErrorText(error));
        return false;
    }
}
