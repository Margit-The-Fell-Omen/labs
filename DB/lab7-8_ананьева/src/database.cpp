#include "database.h"

#include <QFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStringList>

namespace {

QStringList splitSqlStatements(const QString &sql)
{
    QStringList statements;
    QString current;
    current.reserve(sql.size());

    bool inSingleQuote = false;
    bool inDoubleQuote = false;
    bool inLineComment = false;

    for (int i = 0; i < sql.size(); ++i) {
        const QChar ch = sql.at(i);

        if (inLineComment) {
            current.append(ch);
            if (ch == QLatin1Char('\n'))
                inLineComment = false;
            continue;
        }

        if (!inSingleQuote && !inDoubleQuote && ch == QLatin1Char('-')
            && i + 1 < sql.size() && sql.at(i + 1) == QLatin1Char('-')) {
            inLineComment = true;
            current.append(ch);
            continue;
        }

        if (ch == QLatin1Char('\'') && !inDoubleQuote) {
            if (inSingleQuote && i + 1 < sql.size() && sql.at(i + 1) == QLatin1Char('\'')) {
                current.append(ch);
                current.append(sql.at(++i));
                continue;
            }
            inSingleQuote = !inSingleQuote;
            current.append(ch);
            continue;
        }

        if (ch == QLatin1Char('"') && !inSingleQuote) {
            inDoubleQuote = !inDoubleQuote;
            current.append(ch);
            continue;
        }

        if (ch == QLatin1Char(';') && !inSingleQuote && !inDoubleQuote) {
            const QString trimmed = current.trimmed();
            if (!trimmed.isEmpty())
                statements.append(trimmed);
            current.clear();
            continue;
        }

        current.append(ch);
    }

    const QString trimmed = current.trimmed();
    if (!trimmed.isEmpty())
        statements.append(trimmed);
    return statements;
}

} // namespace

DatabaseConfig defaultDatabaseConfig()
{
    DatabaseConfig config;
    const QString host = qEnvironmentVariable("VIDEO_RENTAL_PG_HOST");
    if (!host.trimmed().isEmpty())
        config.host = host.trimmed();

    bool ok = false;
    const int port = qEnvironmentVariable("VIDEO_RENTAL_PG_PORT").toInt(&ok);
    if (ok && port > 0)
        config.port = port;

    const QString database = qEnvironmentVariable("VIDEO_RENTAL_PG_DB");
    if (!database.trimmed().isEmpty())
        config.database = database.trimmed();

    const QString user = qEnvironmentVariable("VIDEO_RENTAL_PG_USER");
    if (!user.trimmed().isEmpty())
        config.user = user.trimmed();

    const QString password = qEnvironmentVariable("VIDEO_RENTAL_PG_PASSWORD");
    if (!password.isEmpty())
        config.password = password;

    return config;
}

Database::Database(QObject *parent)
    : QObject(parent)
{
    const QString connectionName = QStringLiteral("video_rental_postgres");
    if (!QSqlDatabase::contains(connectionName)) {
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QPSQL"), connectionName);
    } else {
        m_db = QSqlDatabase::database(connectionName);
    }
}

Database::~Database() = default;

bool Database::open(const DatabaseConfig &config, QString *error)
{
    m_lastError.clear();
    m_config = config;

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QPSQL"))) {
        m_lastError = QStringLiteral(
            "Драйвер QPSQL не найден. Установите Qt PostgreSQL driver "
            "(libqsqlpsql) и укажите QT_PLUGIN_PATH.");
        if (error)
            *error = m_lastError;
        return false;
    }

    if (m_db.isOpen())
        m_db.close();

    m_db.setHostName(config.host);
    m_db.setPort(config.port);
    m_db.setDatabaseName(config.database);
    m_db.setUserName(config.user);
    m_db.setPassword(config.password);
    m_db.setConnectOptions(QStringLiteral("connect_timeout=5"));

    if (!m_db.open()) {
        m_lastError = m_db.lastError().text();
        m_lastError += QStringLiteral(
            "\n\nПроверьте, что PostgreSQL запущен и база %1 доступна.\n"
            "Для локального демонстрационного сервера выполните ./db/start.sh.\n"
            "Параметры подключения можно задать переменными VIDEO_RENTAL_PG_HOST, "
            "VIDEO_RENTAL_PG_PORT, VIDEO_RENTAL_PG_DB, VIDEO_RENTAL_PG_USER, "
            "VIDEO_RENTAL_PG_PASSWORD.")
                          .arg(config.database);
        if (error)
            *error = m_lastError;
        return false;
    }

    QSqlQuery setup(m_db);
    if (!setup.exec(QStringLiteral("SET search_path TO public"))) {
        m_lastError = setup.lastError().text();
        if (error)
            *error = m_lastError;
        return false;
    }

    if (!initializeSchema(error))
        return false;

    return true;
}

void Database::close()
{
    if (m_db.isOpen())
        m_db.close();
}

QString Database::description() const
{
    return QStringLiteral("%1:%2/%3")
        .arg(m_config.host)
        .arg(m_config.port)
        .arg(m_config.database);
}

QStringList Database::tables() const
{
    QStringList result;
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral(
            "SELECT table_name FROM information_schema.tables "
            "WHERE table_schema = 'public' AND table_type = 'BASE TABLE' "
            "ORDER BY table_name"))) {
        return result;
    }
    while (query.next())
        result.append(query.value(0).toString());
    return result;
}

QVector<ColumnInfo> Database::columns(const QString &table) const
{
    QVector<ColumnInfo> result;
    QSqlQuery query(m_db);
    query.prepare(QStringLiteral(
        "SELECT a.attname, "
        "       format_type(a.atttypid, a.atttypmod) AS data_type, "
        "       a.attnotnull, "
        "       COALESCE(i.indisprimary, false) AS is_primary, "
        "       COALESCE(pg_get_expr(ad.adbin, ad.adrelid), '') AS default_expr "
        "FROM pg_attribute a "
        "JOIN pg_class c ON c.oid = a.attrelid "
        "JOIN pg_namespace n ON n.oid = c.relnamespace "
        "LEFT JOIN pg_index i ON i.indrelid = a.attrelid "
        "     AND a.attnum = ANY(i.indkey) AND i.indisprimary "
        "LEFT JOIN pg_attrdef ad ON ad.adrelid = a.attrelid AND ad.adnum = a.attnum "
        "WHERE n.nspname = 'public' AND c.relname = :table "
        "  AND a.attnum > 0 AND NOT a.attisdropped "
        "ORDER BY a.attnum"));
    query.bindValue(QStringLiteral(":table"), table);
    if (!query.exec())
        return result;

    while (query.next()) {
        ColumnInfo info;
        info.name = query.value(0).toString();
        info.type = query.value(1).toString();
        info.notNull = query.value(2).toBool();
        info.primaryKey = query.value(3).toBool();
        const QString defaultValue = query.value(4).toString();
        info.autoIncrement = defaultValue.contains(QStringLiteral("nextval"),
                                                   Qt::CaseInsensitive)
            || defaultValue.contains(QStringLiteral("identity"), Qt::CaseInsensitive);
        result.append(info);
    }
    return result;
}

qlonglong Database::rowCount(const QString &table, QString *error) const
{
    QSqlQuery query(m_db);
    if (!query.exec(QStringLiteral("SELECT COUNT(*) FROM %1")
                        .arg(quoteIdentifier(table)))) {
        if (error)
            *error = query.lastError().text();
        return -1;
    }
    if (!query.next())
        return 0;
    return query.value(0).toLongLong();
}

bool Database::execute(const QString &sql, QString *error)
{
    QSqlQuery query(m_db);
    if (!query.exec(sql)) {
        m_lastError = query.lastError().text();
        if (error)
            *error = m_lastError;
        return false;
    }
    return true;
}

bool Database::addColumn(const QString &table, const QString &column, const QString &type,
                         bool notNull, const QString &defaultValue, QString *error)
{
    static const QStringList allowedTypes = {
        QStringLiteral("TEXT"), QStringLiteral("INTEGER"), QStringLiteral("REAL"),
        QStringLiteral("NUMERIC"), QStringLiteral("DATE"), QStringLiteral("BOOLEAN")
    };
    const QString upperType = type.trimmed().toUpper();
    if (!allowedTypes.contains(upperType)) {
        m_lastError = QStringLiteral("Недопустимый тип поля: %1").arg(type);
        if (error)
            *error = m_lastError;
        return false;
    }

    QString sql = QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3")
                      .arg(quoteIdentifier(table), quoteIdentifier(column), upperType);

    if (!defaultValue.trimmed().isEmpty()) {
        QString escaped = defaultValue;
        escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
        sql += QStringLiteral(" DEFAULT '%1'").arg(escaped);
    }

    if (notNull) {
        if (defaultValue.trimmed().isEmpty()) {
            m_lastError = QStringLiteral(
                "Для поля NOT NULL в PostgreSQL необходимо значение по умолчанию: "
                "существующие строки не должны содержать NULL.");
            if (error)
                *error = m_lastError;
            return false;
        }
        sql += QStringLiteral(" NOT NULL");
    }

    return execute(sql, error);
}

bool Database::dropColumn(const QString &table, const QString &column, QString *error)
{
    return execute(QStringLiteral("ALTER TABLE %1 DROP COLUMN %2")
                       .arg(quoteIdentifier(table), quoteIdentifier(column)), error);
}

bool Database::renameColumn(const QString &table, const QString &from, const QString &to,
                            QString *error)
{
    return execute(QStringLiteral("ALTER TABLE %1 RENAME COLUMN %2 TO %3")
                       .arg(quoteIdentifier(table), quoteIdentifier(from),
                            quoteIdentifier(to)),
                   error);
}

QString Database::quoteIdentifier(const QString &identifier)
{
    QString escaped = identifier;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

bool Database::initializeSchema(QString *error)
{
    QSqlQuery check(m_db);
    if (!check.exec(QStringLiteral("SELECT to_regclass('public.publisher')"))) {
        m_lastError = check.lastError().text();
        if (error)
            *error = m_lastError;
        return false;
    }
    if (check.next() && !check.value(0).isNull())
        return true;

    if (!runSqlScript(QStringLiteral(":/db/schema.sql"), error))
        return false;
    if (!runSqlScript(QStringLiteral(":/db/seed.sql"), error))
        return false;
    return true;
}

bool Database::runSqlScript(const QString &resourcePath, QString *error)
{
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_lastError = QStringLiteral("Не удалось открыть ресурс %1").arg(resourcePath);
        if (error)
            *error = m_lastError;
        return false;
    }

    const QString script = QString::fromUtf8(file.readAll());
    const QStringList statements = splitSqlStatements(script);

    if (!m_db.transaction()) {
        m_lastError = m_db.lastError().text();
        if (error)
            *error = m_lastError;
        return false;
    }

    for (const QString &statement : statements) {
        QSqlQuery query(m_db);
        if (!query.exec(statement)) {
            m_lastError = QStringLiteral("%1\nЗапрос: %2")
                              .arg(query.lastError().text(), statement.left(400));
            m_db.rollback();
            if (error)
                *error = m_lastError;
            return false;
        }
    }

    if (!m_db.commit()) {
        m_lastError = m_db.lastError().text();
        if (error)
            *error = m_lastError;
        return false;
    }
    return true;
}
