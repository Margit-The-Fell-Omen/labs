#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QStringList>
#include <QVector>

struct ColumnInfo {
    QString name;
    QString type;
    bool primaryKey = false;
    bool notNull = false;
    bool autoIncrement = false;
};

struct DatabaseConfig {
    QString host = QStringLiteral("127.0.0.1");
    int port = 55432;
    QString database = QStringLiteral("video_rental");
    QString user = QStringLiteral("video_rental");
    QString password = QStringLiteral("video_rental");
};

DatabaseConfig defaultDatabaseConfig();

class Database : public QObject
{
    Q_OBJECT

public:
    explicit Database(QObject *parent = nullptr);
    ~Database() override;

    bool open(const DatabaseConfig &config, QString *error = nullptr);
    void close();

    QSqlDatabase handle() const { return m_db; }
    DatabaseConfig config() const { return m_config; }
    QString description() const;
    QString lastError() const { return m_lastError; }

    QStringList tables() const;
    QVector<ColumnInfo> columns(const QString &table) const;
    qlonglong rowCount(const QString &table, QString *error = nullptr) const;

    bool execute(const QString &sql, QString *error = nullptr);
    bool addColumn(const QString &table, const QString &column, const QString &type,
                   bool notNull, const QString &defaultValue, QString *error = nullptr);
    bool dropColumn(const QString &table, const QString &column, QString *error = nullptr);
    bool renameColumn(const QString &table, const QString &from, const QString &to,
                      QString *error = nullptr);

    static QString quoteIdentifier(const QString &identifier);

private:
    bool initializeSchema(QString *error);
    bool runSqlScript(const QString &resourcePath, QString *error);
    QSqlDatabase m_db;
    DatabaseConfig m_config;
    QString m_lastError;
};
