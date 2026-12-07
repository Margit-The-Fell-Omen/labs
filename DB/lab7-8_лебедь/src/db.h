#pragma once

#include <windows.h>

#include <stdexcept>
#include <string>
#include <vector>

struct DbError : std::runtime_error {
    explicit DbError(const std::string &message) : std::runtime_error(message) {}
};

struct ResultSet {
    std::vector<std::string> columns;
    std::vector<std::vector<std::string>> rows;
    std::vector<std::vector<bool>> nulls;
    long long affectedRows = 0;
    std::string command;

    size_t rowCount() const { return rows.size(); }
    size_t columnCount() const { return columns.size(); }
    bool empty() const { return rows.empty(); }
    const std::string &value(size_t row, size_t column) const { return rows[row][column]; }
    bool isNull(size_t row, size_t column) const { return nulls[row][column]; }
};

struct ConnParams {
    std::wstring host = L"127.0.0.1";
    std::wstring port = L"55433";
    std::wstring database = L"tax_administration";
    std::wstring user = L"tax_admin";
    std::wstring password = L"tax_admin";
    std::wstring toDisplay() const;
};

class PgDatabase {
public:
    PgDatabase();
    ~PgDatabase();
    PgDatabase(const PgDatabase &) = delete;
    PgDatabase &operator=(const PgDatabase &) = delete;

    void connect(const ConnParams &params);
    void disconnect();
    bool connected() const;
    const ConnParams &params() const { return params_; }

    ResultSet exec(const std::string &sql);
    std::string quoteLiteral(const std::string &value);
    std::string quoteIdent(const std::string &value);
    std::string lastError() const;
    std::wstring serverVersion() const;
    int serverVersionNumber() const;

private:
    void *connection_ = nullptr;
    ConnParams params_;
    int serverVersion_ = 0;
};

class PgTransaction {
public:
    explicit PgTransaction(PgDatabase &database);
    ~PgTransaction();
    PgTransaction(const PgTransaction &) = delete;
    PgTransaction &operator=(const PgTransaction &) = delete;
    void commit();

private:
    PgDatabase &database_;
    bool finished_ = false;
};
