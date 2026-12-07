#pragma once

#include <QString>

class QAbstractItemModel;

class XlsxWriter
{
public:
    static bool writeModel(const QString &filePath,
                           QAbstractItemModel *model,
                           const QString &sheetName,
                           const QString &title,
                           const QString &subtitle,
                           QString *error = nullptr);
};
