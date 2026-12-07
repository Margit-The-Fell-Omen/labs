#include "selftest.h"

#include "app.h"
#include "business.h"
#include "catalog.h"
#include "db.h"
#include "ui.h"
#include "util.h"
#include "xlsx.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace {

struct TestLog {
    std::vector<std::wstring> lines;
    int passed = 0;
    int failed = 0;

    void info(const std::wstring &text)
    {
        lines.push_back(text);
    }

    void check(const std::wstring &name, bool condition, const std::wstring &detail = L"")
    {
        if (condition)
            ++passed;
        else
            ++failed;
        lines.push_back((condition ? L"[PASS] " : L"[FAIL] ") + name +
                        (detail.empty() ? L"" : L" — " + detail));
    }

    void section(const std::wstring &title)
    {
        lines.push_back(L"");
        lines.push_back(L"== " + title + L" ==");
    }
};

bool WriteLog(const std::wstring &path, const TestLog &log)
{
    std::wstring text;
    for (const auto &line : log.lines)
        text += line + L"\r\n";
    text += L"\r\nИтого: " + std::to_wstring(log.passed) + L" успешно, " +
            std::to_wstring(log.failed) + L" с ошибкой.\r\n";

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

std::wstring JoinNumbers(const std::vector<std::wstring> &items)
{
    std::wstring result;
    for (size_t i = 0; i < items.size(); ++i) {
        if (i)
            result += L", ";
        result += items[i];
    }
    return result;
}

} // namespace

int RunSelfTest(const std::wstring &outputPath)
{
    TestLog log;
    log.info(L"Самопроверка приложения Tax Administration (ЛР7-8)");
    log.info(L"Дата: " + NowDate() + L" " + NowStamp());
    log.info(L"Подключение: " + g_params.toDisplay());
    log.info(L"Версия сервера: " + g_database.serverVersion());

    log.section(L"Подключение и схема");
    log.check(L"Соединение с PostgreSQL установлено", g_database.connected());

    try {
        ResultSet tables = g_database.exec(
            "SELECT table_name FROM information_schema.tables "
            "WHERE table_schema = 'tax_administration' ORDER BY table_name");
        std::vector<std::wstring> names;
        for (size_t i = 0; i < tables.rowCount(); ++i)
            names.push_back(Utf8ToWide(tables.rows[i][0]));
        log.check(L"В схеме tax_administration восемь таблиц", names.size() >= 8,
                  L"найдено: " + JoinNumbers(names));

        ResultSet counts = g_database.exec(
            "SELECT (SELECT COUNT(*) FROM tax_administration.taxpayers), "
            "(SELECT COUNT(*) FROM tax_administration.tax_returns), "
            "(SELECT COUNT(*) FROM tax_administration.payments)");
        long long taxpayers = std::atoll(counts.rows[0][0].c_str());
        long long returns = std::atoll(counts.rows[0][1].c_str());
        long long payments = std::atoll(counts.rows[0][2].c_str());
        log.check(L"Демонстрационные данные загружены",
                  taxpayers > 0 && returns > 0 && payments > 0,
                  L"налогоплательщиков: " + std::to_wstring(taxpayers) +
                      L", деклараций: " + std::to_wstring(returns) +
                      L", платежей: " + std::to_wstring(payments));
    } catch (const DbError &error) {
        log.check(L"Чтение схемы", false, DbErrorText(error));
    }

    log.section(L"Сохранённые запросы ЛР5–ЛР6 и дополнительные");
    log.check(L"В каталоге 15 сохранённых запросов",
              CatalogQueries().size() == 15,
              L"найдено: " + std::to_wstring(CatalogQueries().size()));
    for (size_t i = 0; i < CatalogQueries().size(); ++i) {
        const QueryInfo &query = CatalogQueries()[i];
        try {
            ResultSet result = g_database.exec(query.sql);
            log.check(L"Запрос " + std::to_wstring(i + 1) + L": " + query.title, true,
                      L"строк: " + std::to_wstring(result.rowCount()));
        } catch (const DbError &error) {
            log.check(L"Запрос " + std::to_wstring(i + 1) + L": " + query.title, false,
                      DbErrorText(error));
        }
    }

    log.section(L"Просмотр таблиц и структура");
    try {
        TableSchema schema = LoadTableSchema(g_database, CatalogTable(2));
        log.check(L"Метаданные таблицы taxpayers загружены", schema.columns.size() >= 5,
                  L"полей: " + std::to_wstring(schema.columns.size()));
        log.check(L"Первичный ключ taxpayers определён",
                  !schema.primaryKeyColumns.empty());
        ResultSet data = g_database.exec("SELECT * FROM tax_administration.taxpayers ORDER BY id");
        log.check(L"Просмотр данных taxpayers", data.rowCount() > 0,
                  L"строк: " + std::to_wstring(data.rowCount()));
    } catch (const DbError &error) {
        log.check(L"Просмотр таблиц", false, DbErrorText(error));
    }

    log.section(L"CRUD и изменение структуры (с откатом)");
    try {
        PgTransaction transaction(g_database);
        ResultSet inserted = g_database.exec(
            "INSERT INTO tax_administration.tax_inspections "
            "(name, postal_code, address, phone_number) VALUES "
            "('Тестовая инспекция', '000000', 'Тестовый адрес', '+000000000000') "
            "RETURNING id");
        long long id = std::atoll(inserted.rows[0][0].c_str());
        log.check(L"Добавление записи", id > 0, L"id: " + std::to_wstring(id));
        g_database.exec("UPDATE tax_administration.tax_inspections SET "
                        "address = 'Изменённый адрес' WHERE id = " + std::to_string(id));
        ResultSet updated = g_database.exec(
            "SELECT address FROM tax_administration.tax_inspections WHERE id = " +
            std::to_string(id));
        log.check(L"Редактирование записи",
                  !updated.empty() && Utf8ToWide(updated.rows[0][0]) == L"Изменённый адрес");
        g_database.exec("DELETE FROM tax_administration.tax_inspections WHERE id = " +
                        std::to_string(id));
        ResultSet deleted = g_database.exec(
            "SELECT 1 FROM tax_administration.tax_inspections WHERE id = " +
            std::to_string(id));
        log.check(L"Удаление записи", deleted.empty());

        g_database.exec("ALTER TABLE tax_administration.taxpayers "
                        "ADD COLUMN selftest_field INTEGER");
        TableSchema changed = LoadTableSchema(g_database, CatalogTable(2));
        log.check(L"Добавление поля", changed.find(L"selftest_field") != nullptr);
        g_database.exec("ALTER TABLE tax_administration.taxpayers "
                        "RENAME COLUMN selftest_field TO selftest_renamed");
        changed = LoadTableSchema(g_database, CatalogTable(2));
        log.check(L"Переименование поля",
                  changed.find(L"selftest_renamed") != nullptr);
        g_database.exec("ALTER TABLE tax_administration.taxpayers "
                        "DROP COLUMN selftest_renamed");
        changed = LoadTableSchema(g_database, CatalogTable(2));
        log.check(L"Удаление поля", changed.find(L"selftest_renamed") == nullptr);
        // Транзакция не подтверждается: все изменения откатываются.
    } catch (const DbError &error) {
        log.check(L"CRUD/DDL", false, DbErrorText(error));
    }

    log.section(L"Бизнес-логика");
    DebtSummary before = LoadDebtSummary(g_database);
    log.check(L"Сводный расчёт задолженности", !before.rows.empty(),
              L"плательщиков: " + std::to_wstring(before.rows.size()) +
                  L", долг: " + FormatMoney(before.totalDebt));

    const DebtorRow *debtor = nullptr;
    for (const DebtorRow &row : before.rows) {
        if (row.debt >= 100.0) {
            debtor = &row;
            break;
        }
    }
    if (!debtor) {
        log.check(L"Есть плательщик с задолженностью для теста", false);
    } else {
        try {
            double amount = std::min(100.0, debtor->debt);
            PaymentResult payment = RegisterPayment(
                g_database, debtor->id, NowDate(), amount, L"BYN",
                L"Самопроверка: тестовый платёж");
            log.check(L"Регистрация платежа", payment.paymentId > 0,
                      L"id: " + std::to_wstring(payment.paymentId));
            log.check(L"Автоматическое распределение платежа",
                      payment.allocated > 0.0 && !payment.allocations.empty(),
                      L"распределено: " + FormatMoney(payment.allocated));
            DebtSummary afterPayment = LoadDebtSummary(g_database);
            log.check(L"Задолженность уменьшилась после платежа",
                      afterPayment.totalDebt < before.totalDebt - 0.004,
                      L"было: " + FormatMoney(before.totalDebt) +
                          L", стало: " + FormatMoney(afterPayment.totalDebt));
            g_database.exec("DELETE FROM tax_administration.payments WHERE id = " +
                            std::to_string(payment.paymentId));
            DebtSummary restored = LoadDebtSummary(g_database);
            log.check(L"Тестовый платёж удалён, данные восстановлены",
                      std::fabs(restored.totalDebt - before.totalDebt) < 0.01);
        } catch (const DbError &error) {
            log.check(L"Регистрация платежа", false, DbErrorText(error));
        }
    }

    try {
        const TaxRate *vat = nullptr;
        for (const TaxRate &rate : TaxRates())
            if (rate.name == L"НДС")
                vat = &rate;
        AssessmentResult assessment = CreateAssessment(g_database, 1, *vat, NowDate());
        log.check(L"Расчёт и начисление налога", assessment.id > 0 && assessment.amount > 0,
                  L"сумма: " + FormatMoney(assessment.amount));
        g_database.exec("DELETE FROM tax_administration.tax_assessments WHERE id = " +
                        std::to_string(assessment.id));
        log.check(L"Тестовое начисление удалено", true);
    } catch (const DbError &error) {
        log.check(L"Расчёт и начисление налога", false, DbErrorText(error));
    }

    log.section(L"Экспорт XLSX");
    try {
        ResultSet data = g_database.exec(
            "SELECT id, name, phone_number, ownership_type "
            "FROM tax_administration.taxpayers ORDER BY id");
        SheetData sheet = UiResultToSheet(L"Налогоплательщики", data);
        std::wstring exportPath = JoinPath(AppDirectory(), L"exports\\selftest_export.xlsx");
        EnsureDirectory(JoinPath(AppDirectory(), L"exports"));
        std::wstring error;
        bool written = WriteXlsx(exportPath, sheet, error);
        DWORD size = 0;
        HANDLE file = CreateFileW(exportPath.c_str(), GENERIC_READ, FILE_SHARE_READ,
                                  nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            size = GetFileSize(file, nullptr);
            CloseHandle(file);
        }
        log.check(L"Файл XLSX создан", written && size > 1000,
                  exportPath + L", байт: " + std::to_wstring(size));
    } catch (const DbError &error) {
        log.check(L"Экспорт XLSX", false, DbErrorText(error));
    }

    log.section(L"Итог");
    log.info(L"Проверок успешно: " + std::to_wstring(log.passed));
    log.info(L"Проверок с ошибкой: " + std::to_wstring(log.failed));
    WriteLog(outputPath, log);
    OutputDebugStringW((L"Self-test log: " + outputPath + L"\r\n").c_str());
    return log.failed == 0 ? 0 : 1;
}
