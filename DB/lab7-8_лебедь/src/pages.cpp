#include "pages.h"
#include "dialogs.h"
#include "util.h"
#include "xlsx.h"

#include <commctrl.h>
#include <shellapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

constexpr int kPageIdBase = 3000;

constexpr int IdmConnect = 1001;
constexpr int IdmExit = 1002;
constexpr int IdmRefresh = 1003;
constexpr int IdmAbout = 1004;

constexpr int IdmAddRecord = 1101;
constexpr int IdmEditRecord = 1102;
constexpr int IdmDeleteRecord = 1103;
constexpr int IdmAddField = 1104;
constexpr int IdmRenameField = 1105;
constexpr int IdmDropField = 1106;
constexpr int IdmExportTable = 1107;

constexpr int IdmRunQuery = 1201;
constexpr int IdmExportQuery = 1202;

constexpr int IdmPayment = 1301;
constexpr int IdmAssessment = 1302;

std::wstring ExportsDirectory()
{
    std::wstring directory = JoinPath(AppDirectory(), L"exports");
    EnsureDirectory(directory);
    return directory;
}

std::wstring DefaultExportPath(const std::wstring &prefix)
{
    return JoinPath(ExportsDirectory(),
                    SanitizeFileName(prefix + L"_" + NowStamp() + L".xlsx"));
}

void DrawPageHeading(HDC dc, const std::wstring &title, const std::wstring &subtitle,
                     int width)
{
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_fontTitle);
    SetTextColor(dc, g_colorText);
    RECT titleRect{24, 16, width - 24, 52};
    DrawTextW(dc, title.c_str(), -1, &titleRect,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    SelectObject(dc, g_fontSubtitle);
    SetTextColor(dc, g_colorMuted);
    RECT subtitleRect{24, 50, width - 24, 78};
    DrawTextW(dc, subtitle.c_str(), -1, &subtitleRect,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void DrawSectionLabel(HDC dc, const std::wstring &text, int x, int y, int width)
{
    SelectObject(dc, g_fontBold);
    SetTextColor(dc, g_colorText);
    RECT rect{x, y, x + width, y + 24};
    DrawTextW(dc, text.c_str(), -1, &rect,
              DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

std::wstring JoinPrimaryKey(const TableSchema &schema)
{
    if (schema.primaryKeyColumns.empty())
        return L"нет";
    std::wstring result;
    for (size_t index : schema.primaryKeyColumns) {
        if (!result.empty())
            result += L", ";
        result += schema.columns[index].name;
    }
    return result;
}

std::string SqlLiteral(PgDatabase &database, const std::wstring &value)
{
    return database.quoteLiteral(WideToUtf8(value));
}

std::string SqlValue(PgDatabase &database, const std::wstring &value, bool isNull)
{
    if (isNull)
        return "NULL";
    return SqlLiteral(database, value);
}

} // namespace

std::wstring NodeTitle(NodeKind kind, int index)
{
    switch (kind) {
    case NodeKind::Dashboard:
        return L"Обзор";
    case NodeKind::Table:
        return CatalogTable(static_cast<size_t>(index)).title;
    case NodeKind::Query:
        return CatalogQueries().at(static_cast<size_t>(index)).title;
    case NodeKind::Business:
        return L"Налоговый контроль";
    default:
        return L"";
    }
}

// ---------------------------------------------------------------------------
// Page
// ---------------------------------------------------------------------------

void Page::RegisterClass(HINSTANCE instance)
{
    static bool registered = false;
    if (registered)
        return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &Page::WndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g_brushWhite;
    wc.lpszClassName = L"TaxAdminPage";
    RegisterClassExW(&wc);
    registered = true;
}

void Page::Create(HWND parent, int id)
{
    RegisterClass(g_instance);
    hwnd_ = CreateWindowExW(0, L"TaxAdminPage", L"",
                            WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                            0, 0, 100, 100, parent,
                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                            g_instance, this);
    if (!hwnd_)
        return;
    OnCreate();
    ShowWindow(hwnd_, SW_HIDE);
}

void Page::Show(bool visible)
{
    if (hwnd_)
        ShowWindow(hwnd_, visible ? SW_SHOW : SW_HIDE);
}

void Page::Move(int x, int y, int width, int height)
{
    if (hwnd_)
        MoveWindow(hwnd_, x, y, width, height, TRUE);
}

HBRUSH Page::OnCtlColor(HDC dc, HWND control, UINT message)
{
    (void)control;
    if (message == WM_CTLCOLORSTATIC || message == WM_CTLCOLOREDIT ||
        message == WM_CTLCOLORLISTBOX || message == WM_CTLCOLORBTN) {
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, g_colorText);
        SetBkColor(dc, RGB(255, 255, 255));
        return g_brushWhite;
    }
    return nullptr;
}

LRESULT CALLBACK Page::WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    Page *page = reinterpret_cast<Page *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW *create = reinterpret_cast<CREATESTRUCTW *>(lParam);
        page = static_cast<Page *>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(page));
        if (page)
            page->hwnd_ = window;
        return TRUE;
    }
    if (!page)
        return DefWindowProcW(window, message, wParam, lParam);

    switch (message) {
    case WM_SIZE:
        page->OnSize(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_ERASEBKGND: {
        RECT rect;
        GetClientRect(window, &rect);
        FillRect(reinterpret_cast<HDC>(wParam), &rect, g_brushWhite);
        return 1;
    }
    case WM_PAINT: {
        PAINTSTRUCT paint;
        HDC dc = BeginPaint(window, &paint);
        RECT rect;
        GetClientRect(window, &rect);
        FillRect(dc, &rect, g_brushWhite);
        page->OnPaint(dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_COMMAND:
        if (page->OnCommand(LOWORD(wParam), HIWORD(wParam)))
            return 0;
        break;
    case WM_NOTIFY:
        if (page->OnNotify(reinterpret_cast<NMHDR *>(lParam)))
            return 0;
        break;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
    case WM_CTLCOLORBTN: {
        HBRUSH brush = page->OnCtlColor(reinterpret_cast<HDC>(wParam),
                                        reinterpret_cast<HWND>(lParam), message);
        if (brush)
            return reinterpret_cast<LRESULT>(brush);
        break;
    }
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// ---------------------------------------------------------------------------
// DashboardPage
// ---------------------------------------------------------------------------

bool DashboardPage::OnCreate()
{
    paymentsList_ = UiListView(hwnd_, 3001, 24, 252, 600, 300);
    UiAddColumn(paymentsList_, L"ID", 55, LVCFMT_RIGHT);
    UiAddColumn(paymentsList_, L"Налогоплательщик", 200);
    UiAddColumn(paymentsList_, L"Дата", 100, LVCFMT_CENTER);
    UiAddColumn(paymentsList_, L"Сумма", 120, LVCFMT_RIGHT);
    UiAddColumn(paymentsList_, L"Валюта", 70, LVCFMT_CENTER);
    UiAddColumn(paymentsList_, L"Комментарий", 260);
    return true;
}

void DashboardPage::OnSize(int width, int height)
{
    int listHeight = std::max(80, height - 278);
    MoveWindow(paymentsList_, 24, 252, std::max(100, width - 48), listHeight, TRUE);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void DashboardPage::Activate()
{
    Reload();
}

void DashboardPage::Reload()
{
    try {
        ResultSet counts = g_database.exec(
            "SELECT (SELECT COUNT(*) FROM tax_administration.taxpayers), "
            "(SELECT COUNT(*) FROM tax_administration.tax_returns), "
            "(SELECT COUNT(*) FROM tax_administration.payments)");
        if (!counts.empty()) {
            taxpayerCount_ = std::atoll(counts.rows[0][0].c_str());
            returnCount_ = std::atoll(counts.rows[0][1].c_str());
            paymentCount_ = std::atoll(counts.rows[0][2].c_str());
        }
        DebtSummary summary = LoadDebtSummary(g_database);
        debt_ = summary.totalDebt;
        paid_ = summary.totalPaid;

        ResultSet latest = g_database.exec(
            "SELECT p.id, tp.name, p.payment_date, p.payment_amount, p.currency, "
            "COALESCE(p.comment, '') "
            "FROM tax_administration.payments p "
            "JOIN tax_administration.taxpayers tp ON tp.id = p.taxpayer_id "
            "ORDER BY p.payment_date DESC, p.id DESC LIMIT 8");
        UiFillResult(paymentsList_, latest, L"NULL");
        UiResizeColumns(paymentsList_, 300);
        InvalidateRect(hwnd_, nullptr, TRUE);
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка загрузки обзора", DbErrorText(error));
    }
}

void DashboardPage::OnPaint(HDC dc)
{
    RECT client;
    GetClientRect(hwnd_, &client);
    DrawPageHeading(dc, L"Обзор базы данных",
                    L"Сводные показатели налогового учёта tax_administration", client.right);

    int gap = 14;
    int cardWidth = (client.right - 48 - gap * 3) / 4;
    if (cardWidth < 120)
        cardWidth = 120;
    int y = 92;
    int height = 100;
    RECT first{24, y, 24 + cardWidth, y + height};
    RECT second{first.right + gap, y, first.right + gap + cardWidth, y + height};
    RECT third{second.right + gap, y, second.right + gap + cardWidth, y + height};
    RECT fourth{third.right + gap, y, third.right + gap + cardWidth, y + height};

    UiDrawCard(dc, first, L"НАЛОГОПЛАТЕЛЬЩИКИ", std::to_wstring(taxpayerCount_),
               g_colorAccent, g_colorText);
    UiDrawCard(dc, second, L"ДЕКЛАРАЦИИ", std::to_wstring(returnCount_),
               RGB(0x0F, 0x76, 0x6E), g_colorText);
    UiDrawCard(dc, third, L"ПЛАТЕЖИ", std::to_wstring(paymentCount_),
               g_colorAmber, g_colorText);
    UiDrawCard(dc, fourth, L"ЗАДОЛЖЕННОСТЬ, BYN", FormatMoney(debt_),
               debt_ > 0.004 ? g_colorRed : g_colorGreen,
               debt_ > 0.004 ? g_colorRed : g_colorGreen);

    DrawSectionLabel(dc, L"Последние платежи", 24, 214, 300);
    std::wstring paidText = L"Всего оплачено: " + FormatMoney(paid_) + L" BYN";
    SelectObject(dc, g_fontSmall);
    SetTextColor(dc, g_colorMuted);
    RECT paidRect{client.right - 360, 218, client.right - 24, 238};
    DrawTextW(dc, paidText.c_str(), -1, &paidRect,
              DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

// ---------------------------------------------------------------------------
// TablePage
// ---------------------------------------------------------------------------

bool TablePage::OnCreate()
{
    addButton_ = UiButton(hwnd_, L"+ Добавить запись", IdAdd, 24, 88, 150, 30);
    editButton_ = UiButton(hwnd_, L"Изменить", IdEdit, 180, 88, 100, 30);
    deleteButton_ = UiButton(hwnd_, L"Удалить", IdDelete, 286, 88, 92, 30);
    fieldsButton_ = UiButton(hwnd_, L"Поля…", IdFields, 384, 88, 92, 30);
    exportButton_ = UiButton(hwnd_, L"Экспорт .xlsx", IdExport, 482, 88, 130, 30);
    searchLabel_ = UiStatic(hwnd_, L"Поиск:", 0, 0, 94, 50, 20, g_fontSmall);
    searchEdit_ = UiEdit(hwnd_, L"", IdSearch, 0, 92, 220, 26);
    list_ = UiListView(hwnd_, IdList, 24, 132, 600, 300);
    status_ = UiStatic(hwnd_, L"", IdStatus, 24, 0, 600, 20, g_fontSmall);
    return true;
}

void TablePage::OnSize(int width, int height)
{
    int searchWidth = 220;
    int searchX = width - 24 - searchWidth;
    MoveWindow(searchEdit_, searchX, 92, searchWidth, 26, TRUE);
    MoveWindow(searchLabel_, searchX - 56, 96, 52, 20, TRUE);

    int listHeight = std::max(100, height - 166);
    MoveWindow(list_, 24, 132, std::max(100, width - 48), listHeight, TRUE);
    MoveWindow(status_, 24, height - 26, std::max(100, width - 48), 20, TRUE);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void TablePage::Activate()
{
    Reload();
}

void TablePage::Reload()
{
    table_ = CatalogTable(index_);
    try {
        schema_ = LoadTableSchema(g_database, table_);
        std::string sql = "SELECT * FROM " + g_database.quoteIdent(WideToUtf8(table_.schema)) +
                          "." + g_database.quoteIdent(WideToUtf8(table_.name));
        if (!schema_.primaryKeyColumns.empty()) {
            sql += " ORDER BY ";
            for (size_t i = 0; i < schema_.primaryKeyColumns.size(); ++i) {
                if (i)
                    sql += ", ";
                sql += g_database.quoteIdent(
                    WideToUtf8(schema_.columns[schema_.primaryKeyColumns[i]].name));
            }
        }
        data_ = g_database.exec(sql);
        metadataLoaded_ = true;
        statusError_ = false;
        ApplyFilter();
    } catch (const DbError &error) {
        metadataLoaded_ = false;
        statusError_ = true;
        SetWindowTextW(status_, (L"Ошибка: " + DbErrorText(error)).c_str());
        InvalidateRect(status_, nullptr, TRUE);
        ShowError(hwnd_, L"Ошибка загрузки таблицы", DbErrorText(error));
    }
}

void TablePage::ApplyFilter()
{
    if (!metadataLoaded_)
        return;

    wchar_t buffer[512] = {};
    GetWindowTextW(searchEdit_, buffer, static_cast<int>(std::size(buffer)));
    std::wstring filter = Lower(Trim(buffer));

    visible_.clear();
    std::vector<std::vector<std::wstring>> rows;
    std::vector<std::vector<bool>> nulls;
    for (size_t row = 0; row < data_.rowCount(); ++row) {
        bool match = filter.empty();
        std::vector<std::wstring> values;
        values.reserve(data_.columns.size());
        for (size_t column = 0; column < data_.columns.size(); ++column) {
            std::wstring text = data_.isNull(row, column)
                                    ? std::wstring()
                                    : Utf8ToWide(data_.value(row, column));
            values.push_back(text);
            if (!match && Lower(text).find(filter) != std::wstring::npos)
                match = true;
        }
        if (match) {
            visible_.push_back(row);
            rows.push_back(std::move(values));
            nulls.push_back(data_.nulls[row]);
        }
    }

    while (Header_GetItemCount(ListView_GetHeader(list_)) > 0)
        ListView_DeleteColumn(list_, 0);
    for (const auto &column : schema_.columns) {
        bool numeric = column.dataType.find(L"numeric") != std::wstring::npos ||
                       column.dataType.find(L"integer") != std::wstring::npos ||
                       column.dataType.find(L"bigint") != std::wstring::npos ||
                       column.dataType.find(L"smallint") != std::wstring::npos ||
                       column.dataType.find(L"double") != std::wstring::npos ||
                       column.dataType.find(L"real") != std::wstring::npos;
        UiAddColumn(list_, column.label, numeric ? 110 : 140,
                    numeric ? LVCFMT_RIGHT : LVCFMT_LEFT);
    }

    UiFillGrid(list_, rows, nulls, L"");
    UiResizeColumns(list_, 300);
    UpdateStatus();
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void TablePage::UpdateStatus()
{
    if (!metadataLoaded_)
        return;
    std::wstring text = std::to_wstring(visible_.size()) + L" из " +
                        std::to_wstring(data_.rowCount()) + L" записей";
    if (!schema_.primaryKeyColumns.empty())
        text += L" · первичный ключ: " + JoinPrimaryKey(schema_);
    text += L" · " + table_.schema + L"." + table_.name;
    SetWindowTextW(status_, text.c_str());
    statusError_ = false;
    InvalidateRect(status_, nullptr, TRUE);
}

int TablePage::SelectedVisibleRow() const
{
    int selected = ListView_GetNextItem(list_, -1, LVNI_SELECTED);
    if (selected < 0 || static_cast<size_t>(selected) >= visible_.size())
        return -1;
    return selected;
}

std::string TablePage::BuildWhereForRow(size_t row) const
{
    if (schema_.primaryKeyColumns.empty())
        throw DbError("В таблице нет первичного ключа — редактирование через приложение невозможно.");
    std::string where;
    for (size_t index : schema_.primaryKeyColumns) {
        if (!where.empty())
            where += " AND ";
        where += g_database.quoteIdent(WideToUtf8(schema_.columns[index].name));
        if (data_.isNull(row, index))
            where += " IS NULL";
        else
            where += " = " + g_database.quoteLiteral(data_.value(row, index));
    }
    return where;
}

void TablePage::OpenAddRecord()
{
    OpenRecordDialog(0, false);
}

void TablePage::OpenEditFirstRow()
{
    if (visible_.empty())
        return;
    OpenRecordDialog(visible_.front(), true);
}

void TablePage::OpenRecordDialog(size_t rowIndex, bool editing)
{
    if (!metadataLoaded_)
        return;

    RecordValues initial;
    initial.values.resize(schema_.columns.size());
    initial.nulls.assign(schema_.columns.size(), false);

    if (editing) {
        if (rowIndex >= data_.rowCount())
            return;
        for (size_t column = 0; column < schema_.columns.size(); ++column) {
            initial.nulls[column] = data_.isNull(rowIndex, column);
            initial.values[column] = initial.nulls[column]
                                         ? std::wstring()
                                         : Utf8ToWide(data_.value(rowIndex, column));
        }
    } else {
        for (size_t column = 0; column < schema_.columns.size(); ++column) {
            const ColumnInfo &info = schema_.columns[column];
            if (info.autoIncrement) {
                initial.nulls[column] = true;
            } else if (info.defaultValue == L"0" || info.defaultValue == L"0.00") {
                initial.values[column] = L"0";
            }
        }
    }

    RecordDialog dialog(hwnd_, schema_, initial, editing, L"11_edit_record.bmp");
    if (dialog.Show() != IDOK)
        return;

    const RecordValues &values = dialog.Values();
    try {
        if (editing) {
            std::string set;
            for (size_t column = 0; column < schema_.columns.size(); ++column) {
                if (schema_.columns[column].primaryKey)
                    continue;
                if (!set.empty())
                    set += ", ";
                set += g_database.quoteIdent(WideToUtf8(schema_.columns[column].name));
                set += " = " + SqlValue(g_database, values.values[column],
                                        values.nulls[column]);
            }
            if (set.empty())
                throw DbError("Нечего изменять: все поля входят в первичный ключ.");
            std::string sql = "UPDATE " +
                              g_database.quoteIdent(WideToUtf8(table_.schema)) + "." +
                              g_database.quoteIdent(WideToUtf8(table_.name)) +
                              " SET " + set + " WHERE " + BuildWhereForRow(rowIndex);
            g_database.exec(sql);
        } else {
            std::string columns, valuesSql;
            for (size_t column = 0; column < schema_.columns.size(); ++column) {
                if (schema_.columns[column].autoIncrement)
                    continue;
                if (!columns.empty()) {
                    columns += ", ";
                    valuesSql += ", ";
                }
                columns += g_database.quoteIdent(WideToUtf8(schema_.columns[column].name));
                valuesSql += SqlValue(g_database, values.values[column],
                                      values.nulls[column]);
            }
            std::string sql = "INSERT INTO " +
                              g_database.quoteIdent(WideToUtf8(table_.schema)) + "." +
                              g_database.quoteIdent(WideToUtf8(table_.name));
            if (columns.empty()) {
                sql += " DEFAULT VALUES";
            } else {
                sql += " (" + columns + ") VALUES (" + valuesSql + ")";
            }
            g_database.exec(sql);
        }
        Reload();
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка сохранения записи", DbErrorText(error));
    }
}

void TablePage::DeleteSelected()
{
    if (!metadataLoaded_)
        return;
    std::vector<int> selected;
    int item = -1;
    while ((item = ListView_GetNextItem(list_, item, LVNI_SELECTED)) >= 0)
        selected.push_back(item);
    if (selected.empty()) {
        ShowInfo(hwnd_, L"Удаление", L"Выберите одну или несколько записей.");
        return;
    }
    if (!AskYesNo(hwnd_, L"Удаление записей",
                  L"Удалить выбранные записи (" + std::to_wstring(selected.size()) +
                      L")? Действие необратимо."))
        return;

    try {
        PgTransaction transaction(g_database);
        for (int visibleIndex : selected) {
            if (visibleIndex < 0 || static_cast<size_t>(visibleIndex) >= visible_.size())
                continue;
            size_t row = visible_[static_cast<size_t>(visibleIndex)];
            g_database.exec("DELETE FROM " +
                            g_database.quoteIdent(WideToUtf8(table_.schema)) + "." +
                            g_database.quoteIdent(WideToUtf8(table_.name)) +
                            " WHERE " + BuildWhereForRow(row));
        }
        transaction.commit();
        Reload();
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка удаления",
                  DbErrorText(error) +
                      L"\n\nВозможно, запись используется внешним ключом.");
    }
}

void TablePage::ShowFieldMenu()
{
    HMENU popup = CreatePopupMenu();
    AppendMenuW(popup, MF_STRING, 4501, L"Добавить поле…");
    AppendMenuW(popup, MF_STRING, 4502, L"Переименовать поле…");
    AppendMenuW(popup, MF_STRING, 4503, L"Удалить поле…");
    RECT rect;
    GetWindowRect(fieldsButton_, &rect);
    SetForegroundWindow(hwnd_);
    int command = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN,
                                 rect.left, rect.bottom, 0, hwnd_, nullptr);
    DestroyMenu(popup);
    if (command == 4501)
        OpenFieldDialog(FieldDialog::Add);
    else if (command == 4502)
        OpenFieldDialog(FieldDialog::Rename);
    else if (command == 4503)
        OpenFieldDialog(FieldDialog::Drop);
}

void TablePage::OpenFieldDialog(int mode)
{
    if (!metadataLoaded_)
        return;

    FieldDialog dialog(hwnd_, schema_, mode, L"10_add_field.bmp");
    if (dialog.Show() != IDOK)
        return;

    try {
        std::string table = g_database.quoteIdent(WideToUtf8(table_.schema)) + "." +
                            g_database.quoteIdent(WideToUtf8(table_.name));
        if (mode == FieldDialog::Add) {
            if (schema_.find(dialog.Name()) != nullptr)
                throw DbError("Поле с таким именем уже существует.");
            g_database.exec("ALTER TABLE " + table + " ADD COLUMN " +
                            g_database.quoteIdent(WideToUtf8(dialog.Name())) + " " +
                            WideToUtf8(dialog.Type()));
        } else if (mode == FieldDialog::Rename) {
            if (schema_.find(dialog.Name()) != nullptr &&
                dialog.Name() != dialog.OldName())
                throw DbError("Поле с таким именем уже существует.");
            g_database.exec("ALTER TABLE " + table + " RENAME COLUMN " +
                            g_database.quoteIdent(WideToUtf8(dialog.OldName())) + " TO " +
                            g_database.quoteIdent(WideToUtf8(dialog.Name())));
        } else if (mode == FieldDialog::Drop) {
            if (!AskYesNo(hwnd_, L"Удаление поля",
                          L"Удалить поле «" + dialog.OldName() +
                              L"»? Все данные этого столбца будут потеряны."))
                return;
            g_database.exec("ALTER TABLE " + table + " DROP COLUMN " +
                            g_database.quoteIdent(WideToUtf8(dialog.OldName())));
        }
        Reload();
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка изменения структуры", DbErrorText(error));
    }
}

bool TablePage::ExportToFile(const std::wstring &path)
{
    if (!metadataLoaded_) {
        ShowInfo(hwnd_, L"Экспорт", L"Нет данных для экспорта.");
        return false;
    }
    std::vector<std::wstring> headers;
    std::vector<std::vector<std::wstring>> rows;
    std::vector<std::vector<bool>> nulls;
    for (const auto &column : schema_.columns)
        headers.push_back(column.label);

    for (size_t row : visible_) {
        std::vector<std::wstring> values;
        for (size_t column = 0; column < schema_.columns.size(); ++column) {
            values.push_back(data_.isNull(row, column)
                                 ? std::wstring()
                                 : Utf8ToWide(data_.value(row, column)));
        }
        rows.push_back(std::move(values));
        nulls.push_back(data_.nulls[row]);
    }

    SheetData sheet = UiGridToSheet(table_.title, headers, rows, nulls);
    std::wstring error;
    if (!WriteXlsx(path, sheet, error)) {
        ShowError(hwnd_, L"Ошибка экспорта", error);
        return false;
    }
    return true;
}

void TablePage::ExportDialog()
{
    std::wstring path = DefaultExportPath(L"table_" + table_.name);
    if (!UiSaveFileDialog(hwnd_, L"Экспорт таблицы в Excel", path, path))
        return;
    if (path.size() < 5 || Lower(path.substr(path.size() - 5)) != L".xlsx")
        path += L".xlsx";
    if (ExportToFile(path))
        ShowInfo(hwnd_, L"Экспорт завершён",
                 L"Файл сохранён:\n" + path + L"\n\nСтрок: " +
                     std::to_wstring(visible_.size()));
}

bool TablePage::OnCommand(int id, int code)
{
    switch (id) {
    case IdAdd:
        OpenAddRecord();
        return true;
    case IdEdit:
        if (SelectedVisibleRow() >= 0)
            OpenRecordDialog(visible_[static_cast<size_t>(SelectedVisibleRow())], true);
        else
            ShowInfo(hwnd_, L"Изменение", L"Выберите запись в таблице.");
        return true;
    case IdDelete:
        DeleteSelected();
        return true;
    case IdFields:
        ShowFieldMenu();
        return true;
    case IdExport:
        ExportDialog();
        return true;
    case IdSearch:
        if (code == EN_CHANGE) {
            ApplyFilter();
            return true;
        }
        break;
    default:
        break;
    }
    return false;
}

bool TablePage::OnNotify(NMHDR *header)
{
    if (header->hwndFrom == list_ && header->code == LVN_ITEMACTIVATE) {
        int selected = SelectedVisibleRow();
        if (selected >= 0)
            OpenRecordDialog(visible_[static_cast<size_t>(selected)], true);
        return true;
    }
    return false;
}

HBRUSH TablePage::OnCtlColor(HDC dc, HWND control, UINT message)
{
    if (control == status_ && statusError_) {
        SetTextColor(dc, g_colorRed);
        SetBkMode(dc, TRANSPARENT);
        return g_brushWhite;
    }
    return Page::OnCtlColor(dc, control, message);
}

void TablePage::OnPaint(HDC dc)
{
    RECT client;
    GetClientRect(hwnd_, &client);
    std::wstring subtitle = table_.description.empty()
                                ? table_.schema + L"." + table_.name
                                : table_.description;
    DrawPageHeading(dc, table_.title, subtitle, client.right);
}

// ---------------------------------------------------------------------------
// QueryPage
// ---------------------------------------------------------------------------

bool QueryPage::OnCreate()
{
    runButton_ = UiButton(hwnd_, L"Выполнить", IdRun, 500, 86, 120, 30);
    exportButton_ = UiButton(hwnd_, L"Экспорт .xlsx", IdExport, 630, 86, 140, 30);
    sqlLabel_ = UiStatic(hwnd_, L"Сохранённый SQL-запрос (только чтение)", 0,
                         24, 88, 420, 20, g_fontSmall);
    sqlEdit_ = UiEdit(hwnd_, L"", IdSql, 24, 108, 700, 150,
                      ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL |
                          ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL);
    SendMessageW(sqlEdit_, WM_SETFONT, reinterpret_cast<WPARAM>(g_fontMono), TRUE);
    list_ = UiListView(hwnd_, IdList, 24, 274, 700, 300);
    status_ = UiStatic(hwnd_, L"", IdStatus, 24, 0, 700, 20, g_fontSmall);
    return true;
}

void QueryPage::OnSize(int width, int height)
{
    MoveWindow(exportButton_, width - 24 - 140, 86, 140, 30, TRUE);
    MoveWindow(runButton_, width - 24 - 140 - 8 - 120, 86, 120, 30, TRUE);
    MoveWindow(sqlLabel_, 24, 88, std::max(100, width - 360), 20, TRUE);
    MoveWindow(sqlEdit_, 24, 108, std::max(100, width - 48), 150, TRUE);
    int listHeight = std::max(100, height - 314);
    MoveWindow(list_, 24, 274, std::max(100, width - 48), listHeight, TRUE);
    MoveWindow(status_, 24, height - 26, std::max(100, width - 48), 20, TRUE);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void QueryPage::Activate()
{
    query_ = CatalogQueries().at(index_);
    SetWindowTextW(sqlEdit_, Utf8ToWide(query_.sql).c_str());
    Execute();
}

void QueryPage::Execute()
{
    DWORD started = GetTickCount();
    try {
        result_ = g_database.exec(query_.sql);
        error_ = false;
        elapsedMs_ = static_cast<int>(GetTickCount() - started);

        while (Header_GetItemCount(ListView_GetHeader(list_)) > 0)
            ListView_DeleteColumn(list_, 0);
        for (const auto &column : result_.columns) {
            bool numeric = column == "payment_amount" || column == "total_amount" ||
                           column == "tax_amount" || column == "penalty" ||
                           column == "distributed_amount" || column == "allocated_amount" ||
                           column == "debt" || column == "unallocated" ||
                           column == "avg_payment" || column == "min_payment" ||
                           column == "max_payment" || column == "total_paid" ||
                           column == "accrued" || column == "paid" ||
                           column == "distributed" || column == "balance";
            UiAddColumn(list_, Utf8ToWide(column), numeric ? 120 : 160,
                        numeric ? LVCFMT_RIGHT : LVCFMT_LEFT);
        }
        UiFillResult(list_, result_, L"NULL");
        UiResizeColumns(list_, 320);
        std::wstring status = L"Строк: " + std::to_wstring(result_.rowCount()) +
                              L" · время: " + std::to_wstring(elapsedMs_) + L" мс";
        SetWindowTextW(status_, status.c_str());
    } catch (const DbError &error) {
        error_ = true;
        result_ = ResultSet();
        while (Header_GetItemCount(ListView_GetHeader(list_)) > 0)
            ListView_DeleteColumn(list_, 0);
        UiFillGrid(list_, {}, {}, L"NULL");
        std::wstring text = L"Ошибка: " + DbErrorText(error);
        SetWindowTextW(status_, text.c_str());
    }
    InvalidateRect(status_, nullptr, TRUE);
}

bool QueryPage::ExportToFile(const std::wstring &path)
{
    if (error_) {
        ShowInfo(hwnd_, L"Экспорт", L"Сначала выполните запрос без ошибок.");
        return false;
    }
    SheetData sheet = UiResultToSheet(query_.title, result_);
    std::wstring error;
    if (!WriteXlsx(path, sheet, error)) {
        ShowError(hwnd_, L"Ошибка экспорта", error);
        return false;
    }
    return true;
}

void QueryPage::ExportDialog()
{
    std::wstring path = DefaultExportPath(L"query_" + std::to_wstring(index_ + 1));
    if (!UiSaveFileDialog(hwnd_, L"Экспорт результата запроса", path, path))
        return;
    if (path.size() < 5 || Lower(path.substr(path.size() - 5)) != L".xlsx")
        path += L".xlsx";
    if (ExportToFile(path))
        ShowInfo(hwnd_, L"Экспорт завершён",
                 L"Файл сохранён:\n" + path + L"\n\nСтрок: " +
                     std::to_wstring(result_.rowCount()));
}

bool QueryPage::OnCommand(int id, int code)
{
    (void)code;
    if (id == IdRun) {
        Execute();
        return true;
    }
    if (id == IdExport) {
        ExportDialog();
        return true;
    }
    return false;
}

HBRUSH QueryPage::OnCtlColor(HDC dc, HWND control, UINT message)
{
    if (control == status_) {
        SetTextColor(dc, error_ ? g_colorRed : g_colorGreen);
        SetBkMode(dc, TRANSPARENT);
        return g_brushWhite;
    }
    return Page::OnCtlColor(dc, control, message);
}

void QueryPage::OnPaint(HDC dc)
{
    RECT client;
    GetClientRect(hwnd_, &client);
    std::wstring subtitle = query_.description;
    DrawPageHeading(dc, query_.title, subtitle, client.right);
}

// ---------------------------------------------------------------------------
// BusinessPage
// ---------------------------------------------------------------------------

bool BusinessPage::OnCreate()
{
    paymentButton_ = UiButton(hwnd_, L"Зарегистрировать платёж…", IdPayment,
                              0, 86, 200, 30);
    assessmentButton_ = UiButton(hwnd_, L"Начислить налог…", IdAssessment,
                                 0, 86, 170, 30);
    refreshButton_ = UiButton(hwnd_, L"Обновить", IdRefresh, 0, 86, 100, 30);
    list_ = UiListView(hwnd_, IdList, 24, 218, 700, 300);
    status_ = UiStatic(hwnd_, L"", IdStatus, 24, 0, 700, 20, g_fontSmall);
    return true;
}

void BusinessPage::OnSize(int width, int height)
{
    MoveWindow(paymentButton_, width - 24 - 200, 86, 200, 30, TRUE);
    MoveWindow(assessmentButton_, width - 24 - 200 - 8 - 170, 86, 170, 30, TRUE);
    MoveWindow(refreshButton_, width - 24 - 200 - 8 - 170 - 8 - 100, 86, 100, 30, TRUE);
    int listHeight = std::max(100, height - 258);
    MoveWindow(list_, 24, 218, std::max(100, width - 48), listHeight, TRUE);
    MoveWindow(status_, 24, height - 26, std::max(100, width - 48), 20, TRUE);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void BusinessPage::Activate()
{
    Reload();
}

void BusinessPage::Reload()
{
    try {
        summary_ = LoadDebtSummary(g_database);
        error_ = false;

        while (Header_GetItemCount(ListView_GetHeader(list_)) > 0)
            ListView_DeleteColumn(list_, 0);
        UiAddColumn(list_, L"ID", 50, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Налогоплательщик", 190);
        UiAddColumn(list_, L"Инспекция", 190);
        UiAddColumn(list_, L"Начислено", 105, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Оплачено", 100, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Распределено", 115, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Задолженность", 120, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Нераспред.", 105, LVCFMT_RIGHT);
        UiAddColumn(list_, L"Статус", 210);

        std::vector<std::vector<std::wstring>> rows;
        std::vector<std::vector<bool>> nulls;
        for (const DebtorRow &row : summary_.rows) {
            rows.push_back({
                std::to_wstring(row.id),
                row.name,
                row.inspection,
                FormatMoney(row.accrued),
                FormatMoney(row.paid),
                FormatMoney(row.distributed),
                FormatMoney(row.debt),
                FormatMoney(row.unallocated),
                row.status
            });
            nulls.push_back(std::vector<bool>(9, false));
        }
        UiFillGrid(list_, rows, nulls, L"");
        const int widths[] = {42, 145, 170, 88, 84, 96, 102, 88, 150};
        for (int column = 0; column < 9; ++column)
            ListView_SetColumnWidth(list_, column, widths[column]);

        int debtors = 0;
        for (const DebtorRow &row : summary_.rows)
            if (row.debt > 0.004)
                ++debtors;
        std::wstring text = L"Плательщиков: " + std::to_wstring(summary_.rows.size()) +
                            L" · с задолженностью: " + std::to_wstring(debtors) +
                            L" · нераспределённые платежи: " +
                            FormatMoney(summary_.totalUnallocated);
        SetWindowTextW(status_, text.c_str());
        InvalidateRect(hwnd_, nullptr, TRUE);
    } catch (const DbError &error) {
        error_ = true;
        SetWindowTextW(status_, (L"Ошибка: " + DbErrorText(error)).c_str());
        InvalidateRect(hwnd_, nullptr, TRUE);
        ShowError(hwnd_, L"Ошибка бизнес-логики", DbErrorText(error));
    }
}

void BusinessPage::OpenPaymentDialog()
{
    PaymentDialog dialog(hwnd_, L"09_payment_dialog.bmp");
    if (dialog.Show() == IDOK) {
        Reload();
        if (!g_screenshotMode) {
            const PaymentResult &result = dialog.Result();
            std::wstring message =
                L"Платёж №" + std::to_wstring(result.paymentId) +
                L" на сумму " + FormatMoney(result.amount) +
                L" зарегистрирован.\n\nРаспределено: " +
                FormatMoney(result.allocated) + L"\nОстаток: " +
                FormatMoney(result.unallocated);
            if (!result.allocations.empty()) {
                message += L"\n\nРазнесено по начислениям:";
                for (const auto &allocation : result.allocations)
                    message += L"\n  №" + std::to_wstring(allocation.assessmentId) +
                               L" (" + allocation.taxName + L") — " +
                               FormatMoney(allocation.amount);
            }
            ShowInfo(hwnd_, L"Платёж зарегистрирован", message);
        }
    }
}

void BusinessPage::OpenAssessmentDialog()
{
    AssessmentDialog dialog(hwnd_, L"12_assessment_dialog.bmp");
    if (dialog.Show() == IDOK) {
        Reload();
        if (!g_screenshotMode) {
            const AssessmentResult &result = dialog.Result();
            ShowInfo(hwnd_, L"Налог начислен",
                     L"Начисление №" + std::to_wstring(result.id) +
                         L" на сумму " + FormatMoney(result.amount) + L" создано.");
        }
    }
}

bool BusinessPage::OnCommand(int id, int code)
{
    (void)code;
    if (id == IdPayment) {
        OpenPaymentDialog();
        return true;
    }
    if (id == IdAssessment) {
        OpenAssessmentDialog();
        return true;
    }
    if (id == IdRefresh) {
        Reload();
        return true;
    }
    return false;
}

HBRUSH BusinessPage::OnCtlColor(HDC dc, HWND control, UINT message)
{
    if (control == status_) {
        SetTextColor(dc, error_ ? g_colorRed : g_colorMuted);
        SetBkMode(dc, TRANSPARENT);
        return g_brushWhite;
    }
    return Page::OnCtlColor(dc, control, message);
}

void BusinessPage::OnPaint(HDC dc)
{
    RECT client;
    GetClientRect(hwnd_, &client);
    DrawPageHeading(dc, L"Налоговый контроль",
                    L"Бизнес-логика: начисления, платежи, автоматическое распределение и задолженность",
                    client.right);

    int gap = 14;
    int cardWidth = (client.right - 48 - gap * 3) / 4;
    if (cardWidth < 120)
        cardWidth = 120;
    int y = 142;
    int height = 62;
    RECT first{24, y, 24 + cardWidth, y + height};
    RECT second{first.right + gap, y, first.right + gap + cardWidth, y + height};
    RECT third{second.right + gap, y, second.right + gap + cardWidth, y + height};
    RECT fourth{third.right + gap, y, third.right + gap + cardWidth, y + height};

    // Компактные карточки для страницы бизнес-логики.
    auto compactCard = [&](const RECT &rect, const std::wstring &title,
                           const std::wstring &value, COLORREF accent, COLORREF color) {
        HBRUSH brush = CreateSolidBrush(RGB(0xF8, 0xFA, 0xFD));
        HPEN pen = CreatePen(PS_SOLID, 1, g_colorBorder);
        HGDIOBJ oldBrush = SelectObject(dc, brush);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, 8, 8);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(pen);
        DeleteObject(brush);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, g_fontSmall);
        SetTextColor(dc, g_colorMuted);
        RECT titleRect{rect.left + 14, rect.top + 8, rect.right - 10, rect.top + 26};
        DrawTextW(dc, title.c_str(), -1, &titleRect,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, g_fontBold);
        SetTextColor(dc, color);
        RECT valueRect{rect.left + 14, rect.top + 28, rect.right - 10, rect.bottom - 4};
        DrawTextW(dc, value.c_str(), -1, &valueRect,
                  DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    };
    compactCard(first, L"НАЧИСЛЕНО", FormatMoney(summary_.totalAccrued),
                g_colorAccent, g_colorText);
    compactCard(second, L"ОПЛАЧЕНО", FormatMoney(summary_.totalPaid),
                RGB(0x0F, 0x76, 0x6E), g_colorText);
    compactCard(third, L"ЗАДОЛЖЕННОСТЬ", FormatMoney(summary_.totalDebt),
                summary_.totalDebt > 0.004 ? g_colorRed : g_colorGreen,
                summary_.totalDebt > 0.004 ? g_colorRed : g_colorGreen);
    compactCard(fourth, L"НЕ РАСПРЕДЕЛЕНО", FormatMoney(summary_.totalUnallocated),
                g_colorAmber, g_colorText);
}

// ---------------------------------------------------------------------------
// MainWindow
// ---------------------------------------------------------------------------

MainWindow::MainWindow(HINSTANCE instance, std::wstring configPath)
    : instance_(instance), configPath_(std::move(configPath))
{
}

MainWindow::~MainWindow()
{
    if (accelerator_)
        DestroyAcceleratorTable(accelerator_);
}

bool MainWindow::Create()
{
    Page::RegisterClass(instance_);
    BuildMenu();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = &MainWindow::WndProc;
    wc.hInstance = instance_;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = g_brushBackground;
    wc.lpszClassName = L"TaxAdminMainWindow";
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    hwnd_ = CreateWindowExW(WS_EX_APPWINDOW, L"TaxAdminMainWindow",
                            L"Tax Administration — лабораторные работы №7–8",
                            WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1360, 860,
                            nullptr, menu_, instance_, this);
    if (!hwnd_)
        return false;

    if (!OnCreate()) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        return false;
    }
    return true;
}

void MainWindow::Show(int command)
{
    ShowWindow(hwnd_, command);
    UpdateWindow(hwnd_);
    if (g_screenshotMode)
        StartScreenshotSequence();
}

void MainWindow::MessageLoop()
{
    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (accelerator_ && TranslateAcceleratorW(hwnd_, accelerator_, &message))
            continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

void MainWindow::BuildMenu()
{
    menu_ = CreateMenu();
    // Меню передаётся в CreateWindowEx; SetMenu здесь не нужен.
    HMENU fileMenu = CreatePopupMenu();
    AppendMenuW(fileMenu, MF_STRING, IdmConnect, L"Подключение…");
    AppendMenuW(fileMenu, MF_STRING, IdmRefresh, L"Обновить\tF5");
    AppendMenuW(fileMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(fileMenu, MF_STRING, IdmExit, L"Выход");
    AppendMenuW(menu_, MF_POPUP, reinterpret_cast<UINT_PTR>(fileMenu), L"Файл");

    HMENU tableMenu = CreatePopupMenu();
    AppendMenuW(tableMenu, MF_STRING, IdmAddRecord, L"Добавить запись");
    AppendMenuW(tableMenu, MF_STRING, IdmEditRecord, L"Изменить запись");
    AppendMenuW(tableMenu, MF_STRING, IdmDeleteRecord, L"Удалить запись");
    AppendMenuW(tableMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tableMenu, MF_STRING, IdmAddField, L"Добавить поле…");
    AppendMenuW(tableMenu, MF_STRING, IdmRenameField, L"Переименовать поле…");
    AppendMenuW(tableMenu, MF_STRING, IdmDropField, L"Удалить поле…");
    AppendMenuW(tableMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(tableMenu, MF_STRING, IdmExportTable, L"Экспорт таблицы в Excel…");
    AppendMenuW(menu_, MF_POPUP, reinterpret_cast<UINT_PTR>(tableMenu), L"Таблицы");

    HMENU queryMenu = CreatePopupMenu();
    AppendMenuW(queryMenu, MF_STRING, IdmRunQuery, L"Выполнить запрос\tF5");
    AppendMenuW(queryMenu, MF_STRING, IdmExportQuery, L"Экспорт результата в Excel…");
    AppendMenuW(menu_, MF_POPUP, reinterpret_cast<UINT_PTR>(queryMenu), L"Запросы");

    HMENU businessMenu = CreatePopupMenu();
    AppendMenuW(businessMenu, MF_STRING, IdmPayment, L"Зарегистрировать платёж…");
    AppendMenuW(businessMenu, MF_STRING, IdmAssessment, L"Начислить налог…");
    AppendMenuW(menu_, MF_POPUP, reinterpret_cast<UINT_PTR>(businessMenu), L"Бизнес-логика");

    HMENU helpMenu = CreatePopupMenu();
    AppendMenuW(helpMenu, MF_STRING, IdmAbout, L"О программе");
    AppendMenuW(menu_, MF_POPUP, reinterpret_cast<UINT_PTR>(helpMenu), L"Справка");

    ACCEL accel{};
    accel.fVirt = FVIRTKEY;
    accel.key = VK_F5;
    accel.cmd = IdmRefresh;
    accelerator_ = CreateAcceleratorTableW(&accel, 1);
}

bool MainWindow::OnCreate()
{
    statusBar_ = CreateStatusWindowW(WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
                                     L"", hwnd_, 2001);
    SetControlFont(statusBar_, g_fontSmall);

    tree_ = CreateWindowExW(WS_EX_CLIENTEDGE, WC_TREEVIEWW, L"",
                            WS_CHILD | WS_VISIBLE | WS_TABSTOP |
                                TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT |
                                TVS_SHOWSELALWAYS | TVS_FULLROWSELECT |
                                TVS_DISABLEDRAGDROP,
                            14, 14, 286, 600, hwnd_,
                            reinterpret_cast<HMENU>(static_cast<INT_PTR>(2002)),
                            instance_, nullptr);
    SetControlFont(tree_, g_fontBody);
    SetWindowTheme(tree_, L"Explorer", nullptr);
    TreeView_SetBkColor(tree_, RGB(255, 255, 255));
    TreeView_SetTextColor(tree_, g_colorText);
    TreeView_SetLineColor(tree_, RGB(0xD1, 0xD5, 0xDB));
    SendMessageW(tree_, TVM_SETITEMHEIGHT, 24, 0);

    CreatePages();
    BuildTree();

    // Центрируем окно в рабочей области. Это важно для Wine/X11, где
    // CW_USEDEFAULT иногда выбирает позицию за пределами видимой области.
    RECT workArea{};
    if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        int width = std::min(1360, static_cast<int>(workArea.right - workArea.left) - 40);
        int height = std::min(860, static_cast<int>(workArea.bottom - workArea.top) - 40);
        width = std::max(width, 1000);
        height = std::max(height, 680);
        int x = workArea.left + (static_cast<int>(workArea.right - workArea.left) - width) / 2;
        int y = workArea.top + (static_cast<int>(workArea.bottom - workArea.top) - height) / 2;
        SetWindowPos(hwnd_, nullptr, x, y, width, height,
                     SWP_NOZORDER | SWP_NOACTIVATE);
    }

    OnSize();
    UpdateMenuState();

    std::wstring status = g_database.serverVersion() + L" · " +
                          g_params.toDisplay();
    SetStatus(status);
    SelectTreeItem(NodeKind::Dashboard, 0);
    if (!current_)
        ApplyNode(NodeKind::Dashboard, 0);
    return true;
}

void MainWindow::CreatePages()
{
    dashboard_ = new DashboardPage(this);
    pages_.emplace_back(dashboard_);
    dashboard_->Create(hwnd_, kPageIdBase);

    const auto &tables = CatalogTables();
    for (size_t i = 0; i < tables.size(); ++i) {
        auto *page = new TablePage(this, i);
        pages_.emplace_back(page);
        tablePages_.push_back(page);
        page->Create(hwnd_, kPageIdBase + 100 + static_cast<int>(i));
    }

    const auto &queries = CatalogQueries();
    for (size_t i = 0; i < queries.size(); ++i) {
        auto *page = new QueryPage(this, i);
        pages_.emplace_back(page);
        queryPages_.push_back(page);
        page->Create(hwnd_, kPageIdBase + 200 + static_cast<int>(i));
    }

    business_ = new BusinessPage(this);
    pages_.emplace_back(business_);
    business_->Create(hwnd_, kPageIdBase + 400);
}

void MainWindow::BuildTree()
{
    TreeView_DeleteAllItems(tree_);

    auto addItem = [&](HTREEITEM parent, const std::wstring &text,
                       NodeKind kind, int index) -> HTREEITEM {
        TVINSERTSTRUCTW insert{};
        insert.hParent = parent;
        insert.hInsertAfter = TVI_LAST;
        insert.item.mask = TVIF_TEXT | TVIF_PARAM;
        insert.item.pszText = const_cast<wchar_t *>(text.c_str());
        insert.item.lParam = kind == NodeKind::None
                                 ? 0
                                 : (static_cast<LPARAM>(static_cast<int>(kind)) << 16) |
                                       (index + 1);
        return TreeView_InsertItem(tree_, &insert);
    };

    HTREEITEM dashboard = addItem(TVI_ROOT, L"Обзор", NodeKind::Dashboard, 0);

    HTREEITEM tableGroup = addItem(TVI_ROOT, L"ТАБЛИЦЫ", NodeKind::None, 0);
    const auto &tables = CatalogTables();
    for (size_t i = 0; i < tables.size(); ++i)
        addItem(tableGroup, tables[i].title, NodeKind::Table, static_cast<int>(i));

    HTREEITEM lab5 = addItem(TVI_ROOT, L"ЗАПРОСЫ ЛР5", NodeKind::None, 0);
    HTREEITEM lab6 = addItem(TVI_ROOT, L"ЗАПРОСЫ ЛР6", NodeKind::None, 0);
    HTREEITEM extra = addItem(TVI_ROOT, L"ДОПОЛНИТЕЛЬНО", NodeKind::None, 0);
    const auto &queries = CatalogQueries();
    for (size_t i = 0; i < queries.size(); ++i) {
        HTREEITEM parent = lab5;
        if (queries[i].group == QueryGroup::Lab6)
            parent = lab6;
        else if (queries[i].group == QueryGroup::Extra)
            parent = extra;
        addItem(parent, queries[i].title, NodeKind::Query, static_cast<int>(i));
    }

    HTREEITEM businessGroup = addItem(TVI_ROOT, L"БИЗНЕС-ЛОГИКА", NodeKind::None, 0);
    addItem(businessGroup, L"Налоговый контроль", NodeKind::Business, 0);

    TreeView_Expand(tree_, dashboard, TVE_EXPAND);
    TreeView_Expand(tree_, tableGroup, TVE_EXPAND);
    TreeView_Expand(tree_, lab5, TVE_EXPAND);
    TreeView_Expand(tree_, lab6, TVE_EXPAND);
    TreeView_Expand(tree_, extra, TVE_COLLAPSE);
    TreeView_Expand(tree_, businessGroup, TVE_EXPAND);
    (void)dashboard;
}

void MainWindow::OnSize()
{
    if (!hwnd_ || !statusBar_ || !tree_)
        return;
    SendMessageW(statusBar_, WM_SIZE, 0, 0);
    RECT client;
    GetClientRect(hwnd_, &client);
    RECT statusRect;
    GetWindowRect(statusBar_, &statusRect);
    int statusHeight = statusRect.bottom - statusRect.top;

    int treeWidth = 286;
    int clientWidth = static_cast<int>(client.right);
    int clientHeight = static_cast<int>(client.bottom);
    int treeHeight = std::max(100, clientHeight - statusHeight - 28);
    MoveWindow(tree_, 14, 14, treeWidth, treeHeight, TRUE);

    int pageX = 14 + treeWidth + 14;
    int pageY = 14;
    int pageWidth = std::max(100, clientWidth - pageX - 14);
    int pageHeight = std::max(100, clientHeight - statusHeight - 28);
    if (current_)
        current_->Move(pageX, pageY, pageWidth, pageHeight);
    for (auto &page : pages_) {
        if (page.get() != current_)
            page->Move(pageX, pageY, pageWidth, pageHeight);
    }
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void MainWindow::SelectNode(NodeKind kind, int index)
{
    SelectTreeItem(kind, index);
}

void MainWindow::SelectTreeItem(NodeKind kind, int index)
{
    if (!tree_)
        return;
    LPARAM wanted = (static_cast<LPARAM>(static_cast<int>(kind)) << 16) | (index + 1);
    HTREEITEM item = TreeView_GetRoot(tree_);
    while (item) {
        TVITEMW data{};
        data.mask = TVIF_PARAM;
        data.hItem = item;
        if (TreeView_GetItem(tree_, &data) && data.lParam == wanted) {
            TreeView_SelectItem(tree_, item);
            TreeView_EnsureVisible(tree_, item);
            return;
        }
        // Обход дерева в глубину.
        HTREEITEM child = TreeView_GetChild(tree_, item);
        if (child) {
            item = child;
            continue;
        }
        while (item) {
            HTREEITEM sibling = TreeView_GetNextSibling(tree_, item);
            if (sibling) {
                item = sibling;
                break;
            }
            item = TreeView_GetParent(tree_, item);
        }
    }
}

void MainWindow::ApplyNode(NodeKind kind, int index)
{
    Page *target = nullptr;
    if (kind == NodeKind::Dashboard) {
        target = dashboard_;
    } else if (kind == NodeKind::Table && index >= 0 &&
               static_cast<size_t>(index) < tablePages_.size()) {
        target = tablePages_[static_cast<size_t>(index)];
    } else if (kind == NodeKind::Query && index >= 0 &&
               static_cast<size_t>(index) < queryPages_.size()) {
        target = queryPages_[static_cast<size_t>(index)];
    } else if (kind == NodeKind::Business) {
        target = business_;
    }

    if (!target || target == current_)
        return;
    if (current_)
        current_->Show(false);
    current_ = target;
    currentKind_ = kind;
    currentIndex_ = index;
    current_->Show(true);
    OnSize();
    current_->Activate();
    UpdateMenuState();
}

void MainWindow::UpdateMenuState()
{
    HMENU tableMenu = GetSubMenu(menu_, 1);
    HMENU queryMenu = GetSubMenu(menu_, 2);
    HMENU businessMenu = GetSubMenu(menu_, 3);
    UINT tableState = IsTablePage() ? MF_ENABLED : MF_GRAYED;
    UINT queryState = IsQueryPage() ? MF_ENABLED : MF_GRAYED;
    UINT businessState = IsBusinessPage() ? MF_ENABLED : MF_GRAYED;
    for (int id : {IdmAddRecord, IdmEditRecord, IdmDeleteRecord, IdmAddField,
                   IdmRenameField, IdmDropField, IdmExportTable})
        EnableMenuItem(tableMenu, id, MF_BYCOMMAND | tableState);
    for (int id : {IdmRunQuery, IdmExportQuery})
        EnableMenuItem(queryMenu, id, MF_BYCOMMAND | queryState);
    for (int id : {IdmPayment, IdmAssessment})
        EnableMenuItem(businessMenu, id, MF_BYCOMMAND | businessState);
}

bool MainWindow::IsTablePage() const
{
    return currentKind_ == NodeKind::Table && currentIndex_ >= 0;
}

bool MainWindow::IsQueryPage() const
{
    return currentKind_ == NodeKind::Query && currentIndex_ >= 0;
}

bool MainWindow::IsBusinessPage() const
{
    return currentKind_ == NodeKind::Business;
}

void MainWindow::OnCommand(int id, int code)
{
    switch (id) {
    case IdmConnect:
        OpenConnectionDialog();
        return;
    case IdmExit:
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        return;
    case IdmRefresh:
        RefreshCurrent();
        return;
    case IdmAbout:
        ShowInfo(hwnd_, L"О программе",
                 L"Tax Administration\n"
                 L"Лабораторные работы №7–8 по дисциплине «Базы данных»\n\n"
                 L"Студент: Лебедь М.В., группа 450501\n"
                 L"Преподаватель: Силич С.С.\n\n"
                 L"PostgreSQL · C++ · Win32 API · libpq · XLSX");
        return;
    case IdmAddRecord:
    case IdmEditRecord:
    case IdmDeleteRecord:
    case IdmAddField:
    case IdmRenameField:
    case IdmDropField:
    case IdmExportTable:
        if (IsTablePage()) {
            TablePage *page = tablePages_[static_cast<size_t>(currentIndex_)];
            if (id == IdmAddRecord)
                page->OpenAddRecord();
            else if (id == IdmEditRecord)
                SendMessageW(page->Handle(), WM_COMMAND, MAKEWPARAM(4002, 0), 0);
            else if (id == IdmDeleteRecord)
                SendMessageW(page->Handle(), WM_COMMAND, MAKEWPARAM(4003, 0), 0);
            else if (id == IdmAddField)
                page->OpenFieldDialog(FieldDialog::Add);
            else if (id == IdmRenameField)
                page->OpenFieldDialog(FieldDialog::Rename);
            else if (id == IdmDropField)
                page->OpenFieldDialog(FieldDialog::Drop);
            else if (id == IdmExportTable)
                SendMessageW(page->Handle(), WM_COMMAND, MAKEWPARAM(4005, 0), 0);
        }
        return;
    case IdmRunQuery:
    case IdmExportQuery:
        if (IsQueryPage()) {
            QueryPage *page = queryPages_[static_cast<size_t>(currentIndex_)];
            SendMessageW(page->Handle(), WM_COMMAND,
                         MAKEWPARAM(id == IdmRunQuery ? 5001 : 5002, 0), 0);
        }
        return;
    case IdmPayment:
        if (IsBusinessPage())
            business_->OpenPaymentDialog();
        return;
    case IdmAssessment:
        if (IsBusinessPage())
            business_->OpenAssessmentDialog();
        return;
    default:
        break;
    }
    (void)code;
}

void MainWindow::OnNotify(NMHDR *header)
{
    if (header->hwndFrom == tree_ && header->code == TVN_SELCHANGEDW) {
        auto *change = reinterpret_cast<NMTREEVIEWW *>(header);
        if (change->itemNew.lParam == 0) {
            if (TreeView_GetChild(tree_, change->itemNew.hItem))
                TreeView_Expand(tree_, change->itemNew.hItem, TVE_EXPAND);
            return;
        }
        LPARAM data = change->itemNew.lParam;
        NodeKind kind = static_cast<NodeKind>((data >> 16) & 0xFF);
        int index = static_cast<int>(data & 0xFFFF) - 1;
        ApplyNode(kind, index);
    }
}

void MainWindow::RefreshCurrent()
{
    if (current_)
        current_->Refresh();
}

void MainWindow::SetStatus(const std::wstring &text)
{
    if (statusBar_)
        SendMessageW(statusBar_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(text.c_str()));
}

void MainWindow::SaveConfiguration()
{
    WriteIni(configPath_, L"postgres", L"host", g_params.host);
    WriteIni(configPath_, L"postgres", L"port", g_params.port);
    WriteIni(configPath_, L"postgres", L"database", g_params.database);
    WriteIni(configPath_, L"postgres", L"user", g_params.user);
    WriteIni(configPath_, L"postgres", L"password", g_params.password);
}

void MainWindow::OpenConnectionDialog()
{
    ConnectionDialog dialog(hwnd_, g_params);
    if (dialog.Show() != IDOK)
        return;
    try {
        g_database.connect(dialog.Params());
        g_params = dialog.Params();
        SaveConfiguration();
        SetStatus(g_database.serverVersion() + L" · " + g_params.toDisplay());
        if (current_)
            current_->Activate();
    } catch (const DbError &error) {
        ShowError(hwnd_, L"Ошибка подключения", DbErrorText(error));
    }
}

void MainWindow::Capture(const std::wstring &name)
{
    if (!g_screenshotMode || g_screenshotDir.empty())
        return;
    CaptureWindowBmp(hwnd_, JoinPath(g_screenshotDir, name));
}

void MainWindow::StartScreenshotSequence()
{
    if (g_screenshotDir.empty())
        return;
    EnsureDirectory(g_screenshotDir);
    screenshotStep_ = 0;
    screenshotTimer_ = SetTimer(hwnd_, 10, 700, nullptr);
}

void MainWindow::ReloadScreenshotTimer()
{
    if (screenshotTimer_)
        KillTimer(hwnd_, screenshotTimer_);
    screenshotTimer_ = SetTimer(hwnd_, 10, 700, nullptr);
}

void MainWindow::ScreenshotStep()
{
    switch (screenshotStep_) {
    case 0:
        SelectNode(NodeKind::Dashboard, 0);
        screenshotStep_ = 1;
        break;
    case 1:
        Capture(L"01_dashboard.bmp");
        SelectNode(NodeKind::Table, 2);
        screenshotStep_ = 2;
        break;
    case 2:
        Capture(L"02_table_taxpayers.bmp");
        SelectNode(NodeKind::Table, 5);
        screenshotStep_ = 3;
        break;
    case 3:
        Capture(L"03_table_payments.bmp");
        SelectNode(NodeKind::Query, 3);
        screenshotStep_ = 4;
        break;
    case 4:
        Capture(L"04_query_l5_left.bmp");
        SelectNode(NodeKind::Query, 4);
        screenshotStep_ = 5;
        break;
    case 5:
        Capture(L"05_query_l5_right.bmp");
        SelectNode(NodeKind::Query, 9);
        screenshotStep_ = 6;
        break;
    case 6:
        Capture(L"06_query_l6_group.bmp");
        SelectNode(NodeKind::Query, 11);
        screenshotStep_ = 7;
        break;
    case 7:
        Capture(L"07_query_l6_setops.bmp");
        SelectNode(NodeKind::Business, 0);
        screenshotStep_ = 8;
        break;
    case 8:
        Capture(L"08_business.bmp");
        screenshotStep_ = 9;
        KillTimer(hwnd_, screenshotTimer_);
        screenshotTimer_ = 0;
        business_->OpenPaymentDialog();
        ReloadScreenshotTimer();
        break;
    case 9:
        SelectNode(NodeKind::Table, 2);
        screenshotStep_ = 10;
        KillTimer(hwnd_, screenshotTimer_);
        screenshotTimer_ = 0;
        tablePages_[2]->OpenFieldDialog(FieldDialog::Add);
        ReloadScreenshotTimer();
        break;
    case 10:
        screenshotStep_ = 11;
        KillTimer(hwnd_, screenshotTimer_);
        screenshotTimer_ = 0;
        tablePages_[2]->OpenEditFirstRow();
        ReloadScreenshotTimer();
        break;
    case 11:
        tablePages_[2]->ExportToFile(JoinPath(g_screenshotDir, L"table_taxpayers.xlsx"));
        queryPages_[9]->ExportToFile(JoinPath(g_screenshotDir, L"query_l6_group.xlsx"));
        SelectNode(NodeKind::Query, 9);
        screenshotStep_ = 12;
        break;
    case 12:
        Capture(L"12_export_query.bmp");
        screenshotStep_ = 13;
        KillTimer(hwnd_, screenshotTimer_);
        screenshotTimer_ = 0;
        PostMessageW(hwnd_, WM_CLOSE, 0, 0);
        break;
    default:
        break;
    }
}

void MainWindow::OnTimer(UINT_PTR timerId)
{
    if (timerId == 10) {
        KillTimer(hwnd_, screenshotTimer_);
        screenshotTimer_ = 0;
        ScreenshotStep();
        if (screenshotStep_ < 13)
            ReloadScreenshotTimer();
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    MainWindow *main = reinterpret_cast<MainWindow *>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        CREATESTRUCTW *create = reinterpret_cast<CREATESTRUCTW *>(lParam);
        main = static_cast<MainWindow *>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(main));
        if (main)
            main->hwnd_ = window;
        return TRUE;
    }
    if (!main)
        return DefWindowProcW(window, message, wParam, lParam);

    switch (message) {
    case WM_COMMAND:
        main->OnCommand(LOWORD(wParam), HIWORD(wParam));
        return 0;
    case WM_NOTIFY:
        main->OnNotify(reinterpret_cast<NMHDR *>(lParam));
        return 0;
    case WM_SIZE:
        main->OnSize();
        return 0;
    case WM_TIMER:
        main->OnTimer(wParam);
        return 0;
    case WM_GETMINMAXINFO: {
        auto *info = reinterpret_cast<MINMAXINFO *>(lParam);
        info->ptMinTrackSize.x = 1280;
        info->ptMinTrackSize.y = 720;
        return 0;
    }
    case WM_ERASEBKGND: {
        RECT rect;
        GetClientRect(window, &rect);
        FillRect(reinterpret_cast<HDC>(wParam), &rect, g_brushBackground);
        return 1;
    }
    case WM_CLOSE:
        DestroyWindow(window);
        return 0;
    case WM_DESTROY:
        if (main->screenshotTimer_)
            KillTimer(window, main->screenshotTimer_);
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
