#include "business.h"
#include "util.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace {

double ToDouble(const std::string &text)
{
    if (text.empty())
        return 0.0;
    return std::strtod(text.c_str(), nullptr);
}

double RoundMoney(double value)
{
    return std::round(value * 100.0) / 100.0;
}

std::string SqlNumber(double value)
{
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return std::string(buffer);
}

} // namespace

const std::vector<TaxRate> &TaxRates()
{
    static const std::vector<TaxRate> rates = {
        {L"Налог на прибыль", 18.0, L"010101"},
        {L"НДС", 20.0, L"010201"},
        {L"УСН", 6.0, L"010301"}
    };
    return rates;
}

std::wstring KbkForTax(const std::wstring &taxName)
{
    for (const TaxRate &rate : TaxRates()) {
        if (taxName.find(rate.name) != std::wstring::npos)
            return rate.kbk;
    }
    if (taxName.find(L"прибыл") != std::wstring::npos)
        return L"010101";
    if (taxName.find(L"НДС") != std::wstring::npos)
        return L"010201";
    if (taxName.find(L"УСН") != std::wstring::npos)
        return L"010301";
    return L"000000";
}

DebtSummary LoadDebtSummary(PgDatabase &database)
{
    DebtSummary summary;
    const char *sql =
        "WITH accrued AS ("
        "  SELECT tr.taxpayer_id, SUM(ta.tax_amount + COALESCE(ta.penalty, 0)) AS total "
        "  FROM tax_administration.tax_returns tr "
        "  JOIN tax_administration.tax_assessments ta ON ta.return_id = tr.id "
        "  GROUP BY tr.taxpayer_id"
        "), paid AS ("
        "  SELECT taxpayer_id, SUM(payment_amount) AS total "
        "  FROM tax_administration.payments GROUP BY taxpayer_id"
        "), distributed AS ("
        "  SELECT p.taxpayer_id, SUM(pd.distributed_amount) AS total "
        "  FROM tax_administration.payments p "
        "  JOIN tax_administration.payment_distributions pd ON pd.payment_id = p.id "
        "  GROUP BY p.taxpayer_id"
        ") "
        "SELECT tp.id, tp.name, ti.name, "
        "       COALESCE(a.total, 0), COALESCE(p.total, 0), COALESCE(d.total, 0), "
        "       COALESCE(a.total, 0) - COALESCE(d.total, 0), "
        "       COALESCE(p.total, 0) - COALESCE(d.total, 0) "
        "FROM tax_administration.taxpayers tp "
        "JOIN tax_administration.tax_inspections ti ON ti.id = tp.inspection_id "
        "LEFT JOIN accrued a ON a.taxpayer_id = tp.id "
        "LEFT JOIN paid p ON p.taxpayer_id = tp.id "
        "LEFT JOIN distributed d ON d.taxpayer_id = tp.id "
        "ORDER BY (COALESCE(a.total, 0) - COALESCE(d.total, 0)) DESC, tp.name";

    ResultSet result = database.exec(sql);
    for (size_t i = 0; i < result.rowCount(); ++i) {
        DebtorRow row;
        row.id = std::atoll(result.rows[i][0].c_str());
        row.name = Utf8ToWide(result.rows[i][1]);
        row.inspection = Utf8ToWide(result.rows[i][2]);
        row.accrued = ToDouble(result.rows[i][3]);
        row.paid = ToDouble(result.rows[i][4]);
        row.distributed = ToDouble(result.rows[i][5]);
        row.debt = ToDouble(result.rows[i][6]);
        row.unallocated = ToDouble(result.rows[i][7]);
        if (row.debt > 0.004 && row.unallocated > 0.004)
            row.status = L"Долг и нераспределённый платёж";
        else if (row.debt > 0.004)
            row.status = L"Есть задолженность";
        else if (row.unallocated > 0.004)
            row.status = L"Платёж не распределён";
        else
            row.status = L"Расчёты завершены";
        summary.totalAccrued += row.accrued;
        summary.totalPaid += row.paid;
        summary.totalDebt += row.debt;
        summary.totalUnallocated += row.unallocated;
        summary.rows.push_back(row);
    }
    summary.totalAccrued = RoundMoney(summary.totalAccrued);
    summary.totalPaid = RoundMoney(summary.totalPaid);
    summary.totalDebt = RoundMoney(summary.totalDebt);
    summary.totalUnallocated = RoundMoney(summary.totalUnallocated);
    return summary;
}

std::vector<ReturnOption> LoadReturnOptions(PgDatabase &database)
{
    const char *sql =
        "SELECT tr.id, tp.name, tr.total_amount, tr.status "
        "FROM tax_administration.tax_returns tr "
        "JOIN tax_administration.taxpayers tp ON tp.id = tr.taxpayer_id "
        "ORDER BY tr.submission_date DESC, tr.id DESC";
    ResultSet result = database.exec(sql);
    std::vector<ReturnOption> options;
    for (size_t i = 0; i < result.rowCount(); ++i) {
        ReturnOption option;
        option.id = std::atoll(result.rows[i][0].c_str());
        option.taxpayer = Utf8ToWide(result.rows[i][1]);
        option.totalAmount = ToDouble(result.rows[i][2]);
        option.status = Utf8ToWide(result.rows[i][3]);
        options.push_back(option);
    }
    return options;
}

PaymentResult RegisterPayment(PgDatabase &database, long long taxpayerId,
                              const std::wstring &paymentDate, double amount,
                              const std::wstring &currency,
                              const std::wstring &comment)
{
    if (taxpayerId <= 0)
        throw DbError("Не выбран налогоплательщик.");
    if (amount <= 0.0)
        throw DbError("Сумма платежа должна быть положительной.");
    if (currency.size() != 3)
        throw DbError("Код валюты должен состоять из трёх символов.");
    if (!IsValidDate(paymentDate))
        throw DbError("Дата платежа должна быть в формате ГГГГ-ММ-ДД.");

    double money = RoundMoney(amount);
    PgTransaction transaction(database);

    ResultSet taxpayer = database.exec(
        "SELECT name FROM tax_administration.taxpayers WHERE id = " +
        std::to_string(taxpayerId));
    if (taxpayer.empty())
        throw DbError("Налогоплательщик не найден.");

    std::string commentUtf8 = WideToUtf8(comment);
    ResultSet inserted = database.exec(
        "INSERT INTO tax_administration.payments "
        "(taxpayer_id, payment_date, payment_amount, currency, comment) VALUES (" +
        std::to_string(taxpayerId) + ", " +
        database.quoteLiteral(WideToUtf8(paymentDate)) + ", " +
        SqlNumber(money) + ", " +
        database.quoteLiteral(WideToUtf8(currency)) + ", " +
        database.quoteLiteral(commentUtf8) + ") RETURNING id");

    PaymentResult result;
    result.paymentId = std::atoll(inserted.rows[0][0].c_str());
    result.amount = money;

    // Outstanding = начислено по декларации минус уже распределённые суммы.
    ResultSet outstanding = database.exec(
        "SELECT ta.id, ta.return_id, COALESCE(ta.comment, ''), "
        "       (ta.tax_amount + COALESCE(ta.penalty, 0) - "
        "        COALESCE(SUM(pd.distributed_amount), 0))::numeric(15,2) "
        "FROM tax_administration.tax_assessments ta "
        "JOIN tax_administration.tax_returns tr ON tr.id = ta.return_id "
        "LEFT JOIN tax_administration.payment_distributions pd "
        "       ON pd.assessment_id = ta.id "
        "WHERE tr.taxpayer_id = " + std::to_string(taxpayerId) + " "
        "GROUP BY ta.id, ta.return_id, ta.comment, ta.tax_amount, ta.penalty, ta.filing_date "
        "HAVING (ta.tax_amount + COALESCE(ta.penalty, 0) - "
        "        COALESCE(SUM(pd.distributed_amount), 0)) > 0.004 "
        "ORDER BY ta.filing_date, ta.id");

    double remaining = money;
    std::map<long long, double> byReturn;
    for (size_t i = 0; i < outstanding.rowCount() && remaining > 0.004; ++i) {
        long long assessmentId = std::atoll(outstanding.rows[i][0].c_str());
        long long returnId = std::atoll(outstanding.rows[i][1].c_str());
        std::wstring taxName = Utf8ToWide(outstanding.rows[i][2]);
        if (taxName.empty())
            taxName = L"Налог";
        double debt = ToDouble(outstanding.rows[i][3]);
        double allocated = RoundMoney(std::min(remaining, debt));
        if (allocated <= 0.0)
            continue;

        database.exec(
            "INSERT INTO tax_administration.payment_distributions "
            "(payment_id, assessment_id, payment_date, tax_name, kbk, distributed_amount) VALUES (" +
            std::to_string(result.paymentId) + ", " +
            std::to_string(assessmentId) + ", " +
            database.quoteLiteral(WideToUtf8(paymentDate)) + ", " +
            database.quoteLiteral(WideToUtf8(taxName)) + ", " +
            database.quoteLiteral(WideToUtf8(KbkForTax(taxName))) + ", " +
            SqlNumber(allocated) + ")");

        PaymentAllocation allocation;
        allocation.assessmentId = assessmentId;
        allocation.returnId = returnId;
        allocation.taxName = taxName;
        allocation.amount = allocated;
        result.allocations.push_back(allocation);

        byReturn[returnId] += allocated;
        remaining = RoundMoney(remaining - allocated);
    }

    for (const auto &pair : byReturn) {
        database.exec(
            "INSERT INTO tax_administration.payment_declarations "
            "(payment_id, return_id, allocated_amount, link_date) VALUES (" +
            std::to_string(result.paymentId) + ", " +
            std::to_string(pair.first) + ", " +
            SqlNumber(pair.second) + ", " +
            database.quoteLiteral(WideToUtf8(paymentDate)) + ") "
            "ON CONFLICT (payment_id, return_id) DO UPDATE SET "
            "allocated_amount = tax_administration.payment_declarations.allocated_amount + "
            "EXCLUDED.allocated_amount");
    }

    result.allocated = RoundMoney(money - remaining);
    result.unallocated = RoundMoney(remaining);
    transaction.commit();
    return result;
}

AssessmentResult CreateAssessment(PgDatabase &database, long long returnId,
                                  const TaxRate &rate,
                                  const std::wstring &filingDate)
{
    if (returnId <= 0)
        throw DbError("Не выбрана декларация.");
    if (rate.percent <= 0.0 || rate.percent > 100.0)
        throw DbError("Ставка налога должна быть в диапазоне 0–100 %.");
    if (!IsValidDate(filingDate))
        throw DbError("Дата начисления должна быть в формате ГГГГ-ММ-ДД.");

    PgTransaction transaction(database);

    ResultSet declaration = database.exec(
        "SELECT total_amount FROM tax_administration.tax_returns WHERE id = " +
        std::to_string(returnId));
    if (declaration.empty())
        throw DbError("Декларация не найдена.");

    ResultSet duplicate = database.exec(
        "SELECT 1 FROM tax_administration.tax_assessments "
        "WHERE return_id = " + std::to_string(returnId) +
        " AND comment = " + database.quoteLiteral(WideToUtf8(rate.name)) + " LIMIT 1");
    if (!duplicate.empty())
        throw DbError("Этот налог уже начислен по выбранной декларации.");

    double total = ToDouble(declaration.rows[0][0]);
    double amount = RoundMoney(total * rate.percent / 100.0);
    if (amount <= 0.0)
        throw DbError("Рассчитанная сумма налога равна нулю.");

    ResultSet inserted = database.exec(
        "INSERT INTO tax_administration.tax_assessments "
        "(return_id, comment, penalty, tax_amount, filing_date) VALUES (" +
        std::to_string(returnId) + ", " +
        database.quoteLiteral(WideToUtf8(rate.name)) + ", 0, " +
        SqlNumber(amount) + ", " +
        database.quoteLiteral(WideToUtf8(filingDate)) + ") RETURNING id");

    AssessmentResult result;
    result.id = std::atoll(inserted.rows[0][0].c_str());
    result.amount = amount;
    transaction.commit();
    return result;
}
