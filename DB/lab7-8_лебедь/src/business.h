#pragma once

#include "db.h"

#include <string>
#include <vector>

struct DebtorRow {
    long long id = 0;
    std::wstring name;
    std::wstring inspection;
    double accrued = 0.0;
    double paid = 0.0;
    double distributed = 0.0;
    double debt = 0.0;
    double unallocated = 0.0;
    std::wstring status;
};

struct DebtSummary {
    std::vector<DebtorRow> rows;
    double totalAccrued = 0.0;
    double totalPaid = 0.0;
    double totalDebt = 0.0;
    double totalUnallocated = 0.0;
};

struct PaymentAllocation {
    long long assessmentId = 0;
    long long returnId = 0;
    std::wstring taxName;
    double amount = 0.0;
};

struct PaymentResult {
    long long paymentId = 0;
    double amount = 0.0;
    double allocated = 0.0;
    double unallocated = 0.0;
    std::vector<PaymentAllocation> allocations;
};

struct ReturnOption {
    long long id = 0;
    std::wstring taxpayer;
    double totalAmount = 0.0;
    std::wstring status;
};

struct TaxRate {
    std::wstring name;
    double percent = 0.0;
    std::wstring kbk;
};

struct AssessmentResult {
    long long id = 0;
    double amount = 0.0;
};

DebtSummary LoadDebtSummary(PgDatabase &database);
std::vector<ReturnOption> LoadReturnOptions(PgDatabase &database);
const std::vector<TaxRate> &TaxRates();
std::wstring KbkForTax(const std::wstring &taxName);
PaymentResult RegisterPayment(PgDatabase &database, long long taxpayerId,
                              const std::wstring &paymentDate, double amount,
                              const std::wstring &currency,
                              const std::wstring &comment);
AssessmentResult CreateAssessment(PgDatabase &database, long long returnId,
                                  const TaxRate &rate,
                                  const std::wstring &filingDate);
