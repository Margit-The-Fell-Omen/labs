#include "db.h"
#include "util.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

struct pg_conn;
struct pg_result;

namespace {

struct Libpq {
    HMODULE module = nullptr;
    pg_conn *(*connectdb)(const char *) = nullptr;
    int (*status)(const pg_conn *) = nullptr;
    const char *(*errorMessage)(const pg_conn *) = nullptr;
    void (*finish)(pg_conn *) = nullptr;
    pg_result *(*exec)(pg_conn *, const char *) = nullptr;
    int (*resultStatus)(const pg_result *) = nullptr;
    const char *(*resultErrorMessage)(const pg_result *) = nullptr;
    int (*ntuples)(const pg_result *) = nullptr;
    int (*nfields)(const pg_result *) = nullptr;
    const char *(*fname)(const pg_result *, int) = nullptr;
    char *(*getvalue)(const pg_result *, int, int) = nullptr;
    int (*getisnull)(const pg_result *, int, int) = nullptr;
    int (*getlength)(const pg_result *, int, int) = nullptr;
    void (*clear)(pg_result *) = nullptr;
    const char *(*cmdTuples)(const pg_result *) = nullptr;
    const char *(*cmdStatus)(const pg_result *) = nullptr;
    char *(*escapeLiteral)(pg_conn *, const char *, size_t) = nullptr;
    char *(*escapeIdentifier)(pg_conn *, const char *, size_t) = nullptr;
    void (*freemem)(void *) = nullptr;
    int (*setClientEncoding)(pg_conn *, const char *) = nullptr;
    int (*serverVersion)(const pg_conn *) = nullptr;
};

Libpq g_libpq;
bool g_libpqTried = false;
std::wstring g_libpqErrorPath;

template <typename T>
bool Resolve(HMODULE module, const char *name, T &target)
{
    target = reinterpret_cast<T>(GetProcAddress(module, name));
    return target != nullptr;
}

bool LoadLibpq(std::wstring &error)
{
    if (g_libpq.module)
        return true;
    if (g_libpqTried) {
        error = g_libpqErrorPath;
        return false;
    }
    g_libpqTried = true;

    std::vector<std::wstring> candidates;
    if (!g_runtimeDirectory.empty())
        candidates.push_back(JoinPath(g_runtimeDirectory, L"libpq.dll"));
    candidates.push_back(JoinPath(AppDirectory(), L"libpq.dll"));
    candidates.push_back(L"libpq.dll");

    wchar_t programFiles[MAX_PATH * 2] = {};
    if (GetEnvironmentVariableW(L"ProgramFiles", programFiles,
                                static_cast<DWORD>(std::size(programFiles))) > 0) {
        for (const wchar_t *version : {L"17", L"16", L"15", L"14"}) {
            candidates.push_back(std::wstring(programFiles) + L"\\PostgreSQL\\" +
                                 version + L"\\bin\\libpq.dll");
        }
    }

    HMODULE module = nullptr;
    for (const std::wstring &candidate : candidates) {
        bool hasDirectory = candidate.find(L'\\') != std::wstring::npos ||
                            candidate.find(L'/') != std::wstring::npos;
        module = hasDirectory
                     ? LoadLibraryExW(candidate.c_str(), nullptr,
                                      LOAD_WITH_ALTERED_SEARCH_PATH)
                     : LoadLibraryW(candidate.c_str());
        if (module)
            break;
    }
    if (!module) {
        g_libpqErrorPath =
            L"Не удалось загрузить libpq.dll.\n\n"
            L"Встроенный runtime не удалось извлечь (проверьте права на "
            L"%LOCALAPPDATA%\\TaxAdministration\\lab7-8\\runtime). "
            L"Можно также положить libpq.dll и зависимые библиотеки "
            L"PostgreSQL в каталог программы или установить PostgreSQL 16 "
            L"для Windows.";
        error = g_libpqErrorPath;
        return false;
    }

    bool ok = true;
    ok = Resolve(module, "PQconnectdb", g_libpq.connectdb) && ok;
    ok = Resolve(module, "PQstatus", g_libpq.status) && ok;
    ok = Resolve(module, "PQerrorMessage", g_libpq.errorMessage) && ok;
    ok = Resolve(module, "PQfinish", g_libpq.finish) && ok;
    ok = Resolve(module, "PQexec", g_libpq.exec) && ok;
    ok = Resolve(module, "PQresultStatus", g_libpq.resultStatus) && ok;
    ok = Resolve(module, "PQresultErrorMessage", g_libpq.resultErrorMessage) && ok;
    ok = Resolve(module, "PQntuples", g_libpq.ntuples) && ok;
    ok = Resolve(module, "PQnfields", g_libpq.nfields) && ok;
    ok = Resolve(module, "PQfname", g_libpq.fname) && ok;
    ok = Resolve(module, "PQgetvalue", g_libpq.getvalue) && ok;
    ok = Resolve(module, "PQgetisnull", g_libpq.getisnull) && ok;
    ok = Resolve(module, "PQgetlength", g_libpq.getlength) && ok;
    ok = Resolve(module, "PQclear", g_libpq.clear) && ok;
    ok = Resolve(module, "PQcmdTuples", g_libpq.cmdTuples) && ok;
    ok = Resolve(module, "PQcmdStatus", g_libpq.cmdStatus) && ok;
    ok = Resolve(module, "PQescapeLiteral", g_libpq.escapeLiteral) && ok;
    ok = Resolve(module, "PQescapeIdentifier", g_libpq.escapeIdentifier) && ok;
    ok = Resolve(module, "PQfreemem", g_libpq.freemem) && ok;
    ok = Resolve(module, "PQsetClientEncoding", g_libpq.setClientEncoding) && ok;
    ok = Resolve(module, "PQserverVersion", g_libpq.serverVersion) && ok;

    if (!ok) {
        FreeLibrary(module);
        g_libpqErrorPath = L"Библиотека libpq.dll загружена, но имеет несовместимую версию API.";
        error = g_libpqErrorPath;
        return false;
    }

    g_libpq.module = module;
    return true;
}

std::string EscapeConninfoValue(const std::wstring &value)
{
    std::string utf8 = WideToUtf8(value);
    std::string escaped;
    escaped.reserve(utf8.size() + 8);
    for (char ch : utf8) {
        if (ch == '\\' || ch == '\'')
            escaped.push_back('\\');
        escaped.push_back(ch);
    }
    return "'" + escaped + "'";
}

} // namespace

std::wstring ConnParams::toDisplay() const
{
    return database + L" @ " + host + L":" + port + L" (" + user + L")";
}

PgDatabase::PgDatabase() = default;

PgDatabase::~PgDatabase()
{
    disconnect();
}

bool PgDatabase::connected() const
{
    return connection_ != nullptr && g_libpq.module &&
           g_libpq.status(static_cast<pg_conn *>(connection_)) == 0;
}

void PgDatabase::connect(const ConnParams &params)
{
    disconnect();

    std::wstring loadError;
    if (!LoadLibpq(loadError))
        throw DbError(WideToUtf8(loadError));

    std::string conninfo;
    conninfo += "host=" + EscapeConninfoValue(params.host);
    conninfo += " port=" + EscapeConninfoValue(params.port);
    conninfo += " dbname=" + EscapeConninfoValue(params.database);
    conninfo += " user=" + EscapeConninfoValue(params.user);
    conninfo += " password=" + EscapeConninfoValue(params.password);
    conninfo += " connect_timeout=6 client_encoding='UTF8' application_name='taxadmin_lab7_8'";

    pg_conn *connection = g_libpq.connectdb(conninfo.c_str());
    if (!connection) {
        throw DbError("PQconnectdb вернул NULL.");
    }
    if (g_libpq.status(connection) != 0) {
        std::string message = g_libpq.errorMessage(connection);
        g_libpq.finish(connection);
        throw DbError(message);
    }

    g_libpq.setClientEncoding(connection, "UTF8");
    connection_ = connection;
    params_ = params;
    serverVersion_ = g_libpq.serverVersion(connection);
}

void PgDatabase::disconnect()
{
    if (connection_) {
        if (g_libpq.module)
            g_libpq.finish(static_cast<pg_conn *>(connection_));
        connection_ = nullptr;
    }
    serverVersion_ = 0;
}

std::string PgDatabase::lastError() const
{
    if (!connection_ || !g_libpq.module)
        return "Нет соединения с PostgreSQL.";
    const char *message = g_libpq.errorMessage(static_cast<pg_conn *>(connection_));
    return message ? message : "Неизвестная ошибка PostgreSQL.";
}

ResultSet PgDatabase::exec(const std::string &sql)
{
    if (!connection_)
        throw DbError("Нет соединения с PostgreSQL.");

    pg_result *result = g_libpq.exec(static_cast<pg_conn *>(connection_), sql.c_str());
    if (!result)
        throw DbError(lastError());

    ResultSet output;
    int status = g_libpq.resultStatus(result);
    // PGRES_EMPTY_QUERY = 0, PGRES_COMMAND_OK = 1, PGRES_TUPLES_OK = 2
    if (status != 0 && status != 1 && status != 2) {
        const char *message = g_libpq.resultErrorMessage(result);
        std::string error = message && *message ? message : lastError();
        g_libpq.clear(result);
        throw DbError(error);
    }

    const char *command = g_libpq.cmdStatus(result);
    output.command = command ? command : "";

    if (status == 2) {
        int fields = g_libpq.nfields(result);
        int rows = g_libpq.ntuples(result);
        output.columns.reserve(static_cast<size_t>(fields));
        for (int column = 0; column < fields; ++column) {
            const char *name = g_libpq.fname(result, column);
            output.columns.emplace_back(name && *name ? name : "?column?");
        }
        output.rows.resize(static_cast<size_t>(rows));
        output.nulls.resize(static_cast<size_t>(rows));
        for (int row = 0; row < rows; ++row) {
            output.rows[row].resize(static_cast<size_t>(fields));
            output.nulls[row].resize(static_cast<size_t>(fields), false);
            for (int column = 0; column < fields; ++column) {
                if (g_libpq.getisnull(result, row, column)) {
                    output.nulls[row][column] = true;
                    continue;
                }
                int length = g_libpq.getlength(result, row, column);
                char *value = g_libpq.getvalue(result, row, column);
                if (value)
                    output.rows[row][column].assign(value, static_cast<size_t>(length));
            }
        }
        output.affectedRows = rows;
    } else {
        const char *tuples = g_libpq.cmdTuples(result);
        output.affectedRows = tuples && *tuples ? std::atoll(tuples) : 0;
    }

    g_libpq.clear(result);
    return output;
}

std::string PgDatabase::quoteLiteral(const std::string &value)
{
    if (!connection_)
        throw DbError("Нет соединения с PostgreSQL.");
    char *escaped = g_libpq.escapeLiteral(static_cast<pg_conn *>(connection_),
                                          value.c_str(), value.size());
    if (!escaped)
        throw DbError(lastError());
    std::string result(escaped);
    g_libpq.freemem(escaped);
    return result;
}

std::string PgDatabase::quoteIdent(const std::string &value)
{
    if (!connection_)
        throw DbError("Нет соединения с PostgreSQL.");
    char *escaped = g_libpq.escapeIdentifier(static_cast<pg_conn *>(connection_),
                                             value.c_str(), value.size());
    if (!escaped)
        throw DbError(lastError());
    std::string result(escaped);
    g_libpq.freemem(escaped);
    return result;
}

std::wstring PgDatabase::serverVersion() const
{
    if (serverVersion_ <= 0)
        return L"PostgreSQL";
    return Format(L"PostgreSQL %d.%d", serverVersion_ / 10000,
                  (serverVersion_ / 100) % 100);
}

int PgDatabase::serverVersionNumber() const
{
    return serverVersion_;
}

PgTransaction::PgTransaction(PgDatabase &database) : database_(database)
{
    database_.exec("BEGIN");
}

PgTransaction::~PgTransaction()
{
    if (!finished_) {
        try {
            database_.exec("ROLLBACK");
        } catch (...) {
        }
    }
}

void PgTransaction::commit()
{
    database_.exec("COMMIT");
    finished_ = true;
}
