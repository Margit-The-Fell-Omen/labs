#include "catalog.h"
#include "util.h"

#include <algorithm>
#include <map>

namespace {

const std::vector<TableInfo> kTables = {
    {L"tax_administration", L"tax_inspections", L"Налоговые инспекции",
     L"Справочник инспекций: наименование, индекс, адрес и телефон."},
    {L"tax_administration", L"employees", L"Сотрудники",
     L"Сотрудники инспекций, их должности и контактные данные."},
    {L"tax_administration", L"taxpayers", L"Налогоплательщики",
     L"Организации и индивидуальные предприниматели, прикреплённые к инспекциям."},
    {L"tax_administration", L"tax_returns", L"Налоговые декларации",
     L"Поданные декларации с суммами доходов, статусом и принимающим сотрудником."},
    {L"tax_administration", L"tax_assessments", L"Начисления налогов",
     L"Начисления по декларациям: налог, пеня, комментарий и дата."},
    {L"tax_administration", L"payments", L"Платежи",
     L"Платежи налогоплательщиков в национальной и иностранной валюте."},
    {L"tax_administration", L"payment_distributions", L"Распределение платежей",
     L"Разбивка платежей по начислениям с указанием налога и КБК."},
    {L"tax_administration", L"payment_declarations", L"Связь платежей и деклараций",
     L"Таблица «многие ко многим»: какие декларации закрывает платёж."}
};

const std::vector<QueryInfo> kQueries = {
    {QueryGroup::Lab5,
     L"3.2. Выборка из одной таблицы",
     L"ФИО и должность сотрудников с id >= 2, сортировка по должности. Демонстрирует WHERE и ORDER BY.",
     R"(SELECT full_name, position
FROM tax_administration.employees
WHERE id >= 2
ORDER BY position;)"},
    {QueryGroup::Lab5,
     L"3.3. Внутреннее соединение двух таблиц",
     L"Налогоплательщики и инспекции, к которым они прикреплены (INNER JOIN).",
     R"(SELECT tp.name AS taxpayer, ti.name AS inspection
FROM tax_administration.taxpayers tp
JOIN tax_administration.tax_inspections ti ON tp.inspection_id = ti.id;)"},
    {QueryGroup::Lab5,
     L"3.4. Соединение трёх таблиц",
     L"Декларации вместе с налогоплательщиком и принявшим сотрудником.",
     R"(SELECT tr.id AS return_id, tp.name AS taxpayer, e.full_name AS inspector
FROM tax_administration.tax_returns tr
JOIN tax_administration.taxpayers tp ON tr.taxpayer_id = tp.id
JOIN tax_administration.employees e ON tr.employee_id = e.id;)"},
    {QueryGroup::Lab5,
     L"3.5. Внешнее левое соединение",
     L"Все сотрудники и суммы принятых ими деклараций; сотрудники без деклараций сохраняются (LEFT JOIN).",
     R"(SELECT e.full_name, tr.total_amount
FROM tax_administration.employees e
LEFT JOIN tax_administration.tax_returns tr ON tr.employee_id = e.id;)"},
    {QueryGroup::Lab5,
     L"3.6. Внешнее правое соединение",
     L"Все платежи и налоги, на которые они распределены; нераспределённые платежи сохраняются (RIGHT JOIN).",
     R"(SELECT p.id AS payment_id, p.payment_amount, pd.tax_name
FROM tax_administration.payment_distributions pd
RIGHT JOIN tax_administration.payments p ON pd.payment_id = p.id;)"},
    {QueryGroup::Lab5,
     L"3.7. Соединение с уточняющим условием",
     L"Декларации с суммой 10 000–130 000 и статусом «Принята» или «В обработке» (BETWEEN, IN).",
     R"(SELECT tp.name AS taxpayer, tr.total_amount, ta.tax_amount
FROM tax_administration.tax_returns tr
JOIN tax_administration.taxpayers tp ON tr.taxpayer_id = tp.id
JOIN tax_administration.tax_assessments ta ON ta.return_id = tr.id
WHERE tr.total_amount BETWEEN 10000 AND 130000
AND tr.status IN ('Принята', 'В обработке')
ORDER BY tp.name;)"},
    {QueryGroup::Lab6,
     L"3.2. Подзапрос в WHERE (IN)",
     L"Сотрудники, принявшие декларации на сумму не менее 50 000.",
     R"(SELECT e.full_name
FROM tax_administration.employees e
WHERE e.id IN (
    SELECT tr.employee_id
    FROM tax_administration.tax_returns tr
    WHERE tr.total_amount >= 50000
)
ORDER BY e.full_name;)"},
    {QueryGroup::Lab6,
     L"3.3. Скалярный подзапрос",
     L"Платежи, сумма которых выше средней суммы платежей.",
     R"(SELECT p.id, p.payment_amount, tp.name AS taxpayer
FROM tax_administration.payments p
JOIN tax_administration.taxpayers tp ON tp.id = p.taxpayer_id
WHERE p.payment_amount > (SELECT AVG(payment_amount) FROM tax_administration.payments)
ORDER BY p.payment_amount DESC;)"},
    {QueryGroup::Lab6,
     L"3.4. Агрегатные функции",
     L"Количество платежей, средняя, минимальная и максимальная сумма.",
     R"(SELECT COUNT(*) AS payments_count,
       AVG(payment_amount) AS avg_payment,
       MIN(payment_amount) AS min_payment,
       MAX(payment_amount) AS max_payment
FROM tax_administration.payments;)"},
    {QueryGroup::Lab6,
     L"3.5. GROUP BY и HAVING",
     L"Инспекции с суммарной суммой деклараций больше 60 000: количество налогоплательщиков и деклараций.",
     R"(SELECT ti.name AS inspection,
       COUNT(DISTINCT tp.id) AS taxpayers_count,
       COUNT(tr.id) AS returns_count,
       SUM(tr.total_amount) AS total_declared
FROM tax_administration.tax_inspections ti
LEFT JOIN tax_administration.taxpayers tp ON tp.inspection_id = ti.id
LEFT JOIN tax_administration.tax_returns tr ON tr.taxpayer_id = tp.id
GROUP BY ti.id, ti.name
HAVING SUM(tr.total_amount) > 60000
ORDER BY ti.name;)"},
    {QueryGroup::Lab6,
     L"3.6. Подзапрос в FROM",
     L"Налогоплательщики с суммарной суммой платежей больше 10 000 (производная таблица).",
     R"(SELECT stats.taxpayer, stats.total_paid
FROM (
    SELECT tp.id, tp.name AS taxpayer, SUM(p.payment_amount) AS total_paid
    FROM tax_administration.taxpayers tp
    JOIN tax_administration.payments p ON p.taxpayer_id = tp.id
    GROUP BY tp.id, tp.name
) AS stats
WHERE stats.total_paid > 10000
ORDER BY stats.total_paid DESC;)"},
    {QueryGroup::Lab6,
     L"3.7. UNION, INTERSECT, EXCEPT",
     L"Налогоплательщики с платежом от 10 000 или декларацией от 100 000; есть декларация; нет платежа больше 20 000.",
     R"((SELECT tp.name
 FROM tax_administration.taxpayers tp
 JOIN tax_administration.payments p ON p.taxpayer_id = tp.id
 WHERE p.payment_amount >= 10000
 UNION
 SELECT tp.name
 FROM tax_administration.taxpayers tp
 JOIN tax_administration.tax_returns tr ON tr.taxpayer_id = tp.id
 WHERE tr.total_amount >= 100000)
INTERSECT
(SELECT tp.name
 FROM tax_administration.taxpayers tp
 JOIN tax_administration.tax_returns tr ON tr.taxpayer_id = tp.id)
EXCEPT
(SELECT tp.name
 FROM tax_administration.taxpayers tp
 JOIN tax_administration.payments p ON p.taxpayer_id = tp.id
 WHERE p.payment_amount > 20000);)"},
    {QueryGroup::Extra,
     L"Сводный расчёт по налогоплательщикам",
     L"Начислено, оплачено, распределено, задолженность и нераспределённый остаток по каждому плательщику.",
     R"(WITH accrued AS (
    SELECT tr.taxpayer_id, SUM(ta.tax_amount + COALESCE(ta.penalty, 0)) AS total
    FROM tax_administration.tax_returns tr
    JOIN tax_administration.tax_assessments ta ON ta.return_id = tr.id
    GROUP BY tr.taxpayer_id
), paid AS (
    SELECT taxpayer_id, SUM(payment_amount) AS total
    FROM tax_administration.payments
    GROUP BY taxpayer_id
), distributed AS (
    SELECT p.taxpayer_id, SUM(pd.distributed_amount) AS total
    FROM tax_administration.payments p
    JOIN tax_administration.payment_distributions pd ON pd.payment_id = p.id
    GROUP BY p.taxpayer_id
)
SELECT tp.id,
       tp.name AS taxpayer,
       ti.name AS inspection,
       COALESCE(a.total, 0) AS accrued,
       COALESCE(p.total, 0) AS paid,
       COALESCE(d.total, 0) AS distributed,
       COALESCE(a.total, 0) - COALESCE(d.total, 0) AS debt,
       COALESCE(p.total, 0) - COALESCE(d.total, 0) AS unallocated
FROM tax_administration.taxpayers tp
JOIN tax_administration.tax_inspections ti ON ti.id = tp.inspection_id
LEFT JOIN accrued a ON a.taxpayer_id = tp.id
LEFT JOIN paid p ON p.taxpayer_id = tp.id
LEFT JOIN distributed d ON d.taxpayer_id = tp.id
ORDER BY debt DESC, tp.name;)"},
    {QueryGroup::Extra,
     L"Платежи с нераспределённым остатком",
     L"Платежи, которые ещё не полностью разнесены по начислениям.",
     R"(SELECT p.id AS payment_id,
       tp.name AS taxpayer,
       p.payment_date,
       p.payment_amount,
       COALESCE(SUM(pd.distributed_amount), 0) AS distributed,
       p.payment_amount - COALESCE(SUM(pd.distributed_amount), 0) AS unallocated
FROM tax_administration.payments p
JOIN tax_administration.taxpayers tp ON tp.id = p.taxpayer_id
LEFT JOIN tax_administration.payment_distributions pd ON pd.payment_id = p.id
GROUP BY p.id, tp.name, p.payment_date, p.payment_amount
HAVING p.payment_amount - COALESCE(SUM(pd.distributed_amount), 0) > 0
ORDER BY unallocated DESC, p.id;)"},
    {QueryGroup::Extra,
     L"Нагрузка и собираемость по инспекциям",
     L"Количество плательщиков и деклараций, начислено, оплачено и сальдо по каждой инспекции.",
     R"(WITH returns AS (
    SELECT tr.id, tp.inspection_id
    FROM tax_administration.tax_returns tr
    JOIN tax_administration.taxpayers tp ON tp.id = tr.taxpayer_id
), accrued AS (
    SELECT r.inspection_id, SUM(ta.tax_amount + COALESCE(ta.penalty, 0)) AS total
    FROM returns r
    JOIN tax_administration.tax_assessments ta ON ta.return_id = r.id
    GROUP BY r.inspection_id
), paid AS (
    SELECT tp.inspection_id, SUM(p.payment_amount) AS total
    FROM tax_administration.payments p
    JOIN tax_administration.taxpayers tp ON tp.id = p.taxpayer_id
    GROUP BY tp.inspection_id
)
SELECT ti.name AS inspection,
       (SELECT COUNT(*) FROM tax_administration.taxpayers tp WHERE tp.inspection_id = ti.id) AS taxpayers,
       (SELECT COUNT(*) FROM returns r WHERE r.inspection_id = ti.id) AS tax_returns,
       COALESCE(a.total, 0) AS accrued,
       COALESCE(p.total, 0) AS paid,
       COALESCE(p.total, 0) - COALESCE(a.total, 0) AS balance
FROM tax_administration.tax_inspections ti
LEFT JOIN accrued a ON a.inspection_id = ti.id
LEFT JOIN paid p ON p.inspection_id = ti.id
ORDER BY ti.name;)"}
};

} // namespace

const std::vector<TableInfo> &CatalogTables()
{
    return kTables;
}

const std::vector<QueryInfo> &CatalogQueries()
{
    return kQueries;
}

const TableInfo &CatalogTable(size_t index)
{
    return kTables.at(index);
}

std::wstring QueryGroupTitle(QueryGroup group)
{
    switch (group) {
    case QueryGroup::Lab5: return L"Запросы ЛР5";
    case QueryGroup::Lab6: return L"Запросы ЛР6";
    case QueryGroup::Extra: return L"Дополнительно";
    }
    return L"Запросы";
}

static const std::map<std::wstring, std::wstring> kColumnLabels = {
    {L"id", L"ID"},
    {L"inspection_id", L"Инспекция"},
    {L"full_name", L"ФИО"},
    {L"position", L"Должность"},
    {L"phone_number", L"Телефон"},
    {L"birth_date", L"Дата рождения"},
    {L"postal_code", L"Индекс"},
    {L"address", L"Адрес"},
    {L"taxpayer_id", L"Налогоплательщик"},
    {L"employee_id", L"Сотрудник"},
    {L"submission_date", L"Дата подачи"},
    {L"total_amount", L"Сумма декларации"},
    {L"status", L"Статус"},
    {L"income_details", L"Доходы"},
    {L"return_id", L"Декларация"},
    {L"comment", L"Комментарий"},
    {L"penalty", L"Пеня"},
    {L"tax_amount", L"Сумма налога"},
    {L"filing_date", L"Дата начисления"},
    {L"payment_date", L"Дата платежа"},
    {L"payment_amount", L"Сумма платежа"},
    {L"currency", L"Валюта"},
    {L"payment_id", L"Платёж"},
    {L"assessment_id", L"Начисление"},
    {L"tax_name", L"Налог"},
    {L"kbk", L"КБК"},
    {L"distributed_amount", L"Распределено"},
    {L"allocated_amount", L"Зачтено"},
    {L"link_date", L"Дата связи"},
    {L"ownership_type", L"Форма собственности"}
};

std::wstring ColumnLabel(const std::wstring &table, const std::wstring &column)
{
    if (column == L"name") {
        if (table == L"tax_inspections")
            return L"Инспекция";
        if (table == L"taxpayers")
            return L"Налогоплательщик";
        return L"Название";
    }
    auto it = kColumnLabels.find(column);
    if (it != kColumnLabels.end())
        return it->second;
    return column;
}

std::wstring TableHeaderLabel(const ColumnInfo &column)
{
    return column.label;
}

TableSchema LoadTableSchema(PgDatabase &database, const TableInfo &table)
{
    TableSchema result;
    result.table = table;

    std::string schema = database.quoteLiteral(WideToUtf8(table.schema));
    std::string name = database.quoteLiteral(WideToUtf8(table.name));

    std::string sql =
        "SELECT c.column_name, c.data_type, c.udt_name, c.is_nullable, "
        "COALESCE(c.column_default, ''), "
        "CASE WHEN pk.column_name IS NULL THEN 0 ELSE 1 END "
        "FROM information_schema.columns c "
        "LEFT JOIN ("
        "  SELECT kcu.column_name "
        "  FROM information_schema.table_constraints tc "
        "  JOIN information_schema.key_column_usage kcu "
        "    ON kcu.constraint_name = tc.constraint_name "
        "   AND kcu.table_schema = tc.table_schema "
        "   AND kcu.table_name = tc.table_name "
        "  WHERE tc.constraint_type = 'PRIMARY KEY' "
        "    AND tc.table_schema = " + schema + " "
        "    AND tc.table_name = " + name + " "
        ") pk ON pk.column_name = c.column_name "
        "WHERE c.table_schema = " + schema + " "
        "  AND c.table_name = " + name + " "
        "ORDER BY c.ordinal_position";

    ResultSet rows = database.exec(sql);
    for (size_t i = 0; i < rows.rowCount(); ++i) {
        ColumnInfo column;
        column.name = Utf8ToWide(rows.rows[i][0]);
        column.dataType = Utf8ToWide(rows.rows[i][1]);
        column.udtName = Utf8ToWide(rows.rows[i][2]);
        column.nullable = rows.rows[i][3] == "YES";
        column.defaultValue = Utf8ToWide(rows.rows[i][4]);
        column.primaryKey = rows.rows[i][5] == "1";
        column.autoIncrement = column.defaultValue.rfind(L"nextval(", 0) == 0;
        column.label = ColumnLabel(table.name, column.name);
        if (column.primaryKey)
            result.primaryKeyColumns.push_back(i);
        result.columns.push_back(column);
    }
    return result;
}
