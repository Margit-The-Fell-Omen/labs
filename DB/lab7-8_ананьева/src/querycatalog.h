#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

struct QueryDefinition {
    QString id;
    QString lab;
    QString title;
    QString description;
    QString sql;
    QStringList headers;
};

QStringList tableNames();
QString tableTitle(const QString &table);
QString tableDescription(const QString &table);
QString columnTitle(const QString &table, const QString &column);
QVector<QueryDefinition> queryCatalog();
QString queryLabTitle(const QString &lab);

const QueryDefinition *findQuery(const QString &id);
