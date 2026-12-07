#include "xlsxwriter.h"

#include <QAbstractItemModel>
#include <QByteArray>
#include <QDataStream>
#include <QDateTime>
#include <QFile>
#include <QSaveFile>
#include <QStringList>
#include <QVector>

namespace {

struct ZipEntry {
    QByteArray name;
    QByteArray data;
    quint32 crc = 0;
    quint32 offset = 0;
};

QString xmlEscape(QString value)
{
    value.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    value.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    value.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    value.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    value.replace(QLatin1Char('\''), QStringLiteral("&apos;"));
    return value;
}

QString columnLetters(int index)
{
    QString result;
    int value = index + 1;
    while (value > 0) {
        const int remainder = (value - 1) % 26;
        result.prepend(QChar(QLatin1Char('A').unicode() + remainder));
        value = (value - 1) / 26;
    }
    return result;
}

QString sanitizeSheetName(QString name)
{
    static const QString invalid = QStringLiteral("[]:*?/\\");
    for (const QChar &ch : invalid)
        name.replace(ch, QLatin1Char('_'));
    name = name.trimmed();
    if (name.isEmpty())
        name = QStringLiteral("Экспорт");
    return name.left(31);
}

quint32 crc32(const QByteArray &data)
{
    static quint32 table[256];
    static bool initialized = false;
    if (!initialized) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int j = 0; j < 8; ++j)
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        initialized = true;
    }

    quint32 crc = 0xFFFFFFFFu;
    for (const char ch : data)
        crc = table[(crc ^ static_cast<unsigned char>(ch)) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

void appendU16(QByteArray &out, quint16 value)
{
    out.append(static_cast<char>(value & 0xFF));
    out.append(static_cast<char>((value >> 8) & 0xFF));
}

void appendU32(QByteArray &out, quint32 value)
{
    out.append(static_cast<char>(value & 0xFF));
    out.append(static_cast<char>((value >> 8) & 0xFF));
    out.append(static_cast<char>((value >> 16) & 0xFF));
    out.append(static_cast<char>((value >> 24) & 0xFF));
}

bool writeZip(const QString &path, QVector<ZipEntry> &entries, QString *error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = file.errorString();
        return false;
    }

    const QDateTime now = QDateTime::currentDateTime();
    const quint16 dosTime = static_cast<quint16>((now.time().hour() << 11)
                                                 | (now.time().minute() << 5)
                                                 | (now.time().second() / 2));
    const quint16 dosDate = static_cast<quint16>(((now.date().year() - 1980) << 9)
                                                 | (now.date().month() << 5)
                                                 | now.date().day());

    QByteArray centralDirectory;

    for (ZipEntry &entry : entries) {
        entry.crc = crc32(entry.data);
        entry.offset = static_cast<quint32>(file.pos());

        QByteArray local;
        appendU32(local, 0x04034B50u);
        appendU16(local, 20);
        appendU16(local, 0x0800);
        appendU16(local, 0);
        appendU16(local, dosTime);
        appendU16(local, dosDate);
        appendU32(local, entry.crc);
        appendU32(local, entry.data.size());
        appendU32(local, entry.data.size());
        appendU16(local, static_cast<quint16>(entry.name.size()));
        appendU16(local, 0);
        local.append(entry.name);

        if (file.write(local) != local.size() || file.write(entry.data) != entry.data.size()) {
            if (error)
                *error = file.errorString();
            file.cancelWriting();
            return false;
        }

        appendU32(centralDirectory, 0x02014B50u);
        appendU16(centralDirectory, 20);
        appendU16(centralDirectory, 20);
        appendU16(centralDirectory, 0x0800);
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, dosTime);
        appendU16(centralDirectory, dosDate);
        appendU32(centralDirectory, entry.crc);
        appendU32(centralDirectory, entry.data.size());
        appendU32(centralDirectory, entry.data.size());
        appendU16(centralDirectory, static_cast<quint16>(entry.name.size()));
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0);
        appendU32(centralDirectory, 0);
        appendU32(centralDirectory, entry.offset);
        centralDirectory.append(entry.name);
    }

    const quint32 centralOffset = static_cast<quint32>(file.pos());
    if (file.write(centralDirectory) != centralDirectory.size()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }

    QByteArray end;
    appendU32(end, 0x06054B50u);
    appendU16(end, 0);
    appendU16(end, 0);
    appendU16(end, static_cast<quint16>(entries.size()));
    appendU16(end, static_cast<quint16>(entries.size()));
    appendU32(end, centralDirectory.size());
    appendU32(end, centralOffset);
    appendU16(end, 0);

    if (file.write(end) != end.size()) {
        if (error)
            *error = file.errorString();
        file.cancelWriting();
        return false;
    }

    if (!file.commit()) {
        if (error)
            *error = file.errorString();
        return false;
    }
    return true;
}

QByteArray zipEntry(const QString &name)
{
    QByteArray data = name.toUtf8();
    return data;
}

} // namespace

bool XlsxWriter::writeModel(const QString &filePath,
                            QAbstractItemModel *model,
                            const QString &sheetName,
                            const QString &title,
                            const QString &subtitle,
                            QString *error)
{
    if (!model) {
        if (error)
            *error = QStringLiteral("Модель данных не задана.");
        return false;
    }

    const int columns = model->columnCount();
    if (columns <= 0) {
        if (error)
            *error = QStringLiteral("В таблице нет столбцов для экспорта.");
        return false;
    }

    const int rows = model->rowCount();
    const QString lastColumn = columnLetters(columns - 1);
    const int lastRow = qMax(4, rows + 4);

    QStringList headers;
    QVector<int> widths;
    headers.reserve(columns);
    widths.reserve(columns);

    for (int col = 0; col < columns; ++col) {
        const QString header = model->headerData(col, Qt::Horizontal, Qt::DisplayRole)
                                   .toString()
                                   .trimmed();
        headers.append(header.isEmpty() ? QStringLiteral("Столбец %1").arg(col + 1) : header);
        widths.append(header.size());
    }

    for (int row = 0; row < rows; ++row) {
        for (int col = 0; col < columns; ++col) {
            const QString text = model->index(row, col)
                                     .data(Qt::DisplayRole)
                                     .toString();
            widths[col] = qMax(widths[col], qMin(text.size(), 50));
        }
    }

    QString colsXml;
    for (int col = 0; col < columns; ++col) {
        const int width = qBound(9, static_cast<int>(widths.at(col) * 1.15) + 2, 44);
        colsXml += QStringLiteral("<col min=\"%1\" max=\"%1\" width=\"%2\" customWidth=\"1\"/>")
                       .arg(col + 1)
                       .arg(width);
    }

    auto cell = [](int row, int col, const QString &value, int style, bool numeric,
                   bool integer) {
        const QString ref = columnLetters(col) + QString::number(row);
        if (numeric) {
            const QString number = integer
                ? QString::number(value.toLongLong())
                : QString::number(value.toDouble(), 'f', 2);
            return QStringLiteral("<c r=\"%1\" s=\"%2\"><v>%3</v></c>")
                .arg(ref)
                .arg(style)
                .arg(number);
        }
        if (value.isEmpty())
            return QStringLiteral("<c r=\"%1\" s=\"%2\"/>").arg(ref).arg(style);
        return QStringLiteral("<c r=\"%1\" s=\"%2\" t=\"inlineStr\"><is><t xml:space=\"preserve\">%3</t></is></c>")
            .arg(ref)
            .arg(style)
            .arg(xmlEscape(value));
    };

    QString sheetData;
    sheetData += QStringLiteral("<row r=\"1\" ht=\"30\" customHeight=\"1\">");
    for (int col = 0; col < columns; ++col) {
        if (col == 0)
            sheetData += cell(1, col, title, 1, false, false);
        else
            sheetData += cell(1, col, QString(), 1, false, false);
    }
    sheetData += QStringLiteral("</row>");

    sheetData += QStringLiteral("<row r=\"2\" ht=\"18\" customHeight=\"1\">");
    sheetData += cell(2, 0, subtitle, 2, false, false);
    sheetData += QStringLiteral("</row>");

    sheetData += QStringLiteral("<row r=\"3\" ht=\"8\" customHeight=\"1\"/>");

    sheetData += QStringLiteral("<row r=\"4\" ht=\"32\" customHeight=\"1\">");
    for (int col = 0; col < columns; ++col)
        sheetData += cell(4, col, headers.at(col), 3, false, false);
    sheetData += QStringLiteral("</row>");

    for (int row = 0; row < rows; ++row) {
        const int excelRow = row + 5;
        sheetData += QStringLiteral("<row r=\"%1\" ht=\"20\" customHeight=\"1\">").arg(excelRow);
        for (int col = 0; col < columns; ++col) {
            const QModelIndex index = model->index(row, col);
            const QVariant value = index.data(Qt::DisplayRole);
            const int typeId = value.typeId();
            const bool integer = (typeId == QMetaType::Int
                                  || typeId == QMetaType::LongLong
                                  || typeId == QMetaType::UInt
                                  || typeId == QMetaType::ULongLong);
            const bool numeric = integer || typeId == QMetaType::Double
                                 || typeId == QMetaType::Float;
            const int style = numeric ? (integer ? (row % 2 ? 9 : 6) : (row % 2 ? 8 : 5))
                                      : (row % 2 ? 7 : 4);
            const QString text = numeric ? value.toString() : value.toString();
            sheetData += cell(excelRow, col, text, style, numeric, integer);
        }
        sheetData += QStringLiteral("</row>");
    }

    const QString dimension = QStringLiteral("A1:%1%2").arg(lastColumn).arg(lastRow);
    const QString autoFilter = QStringLiteral("A4:%1%2").arg(lastColumn).arg(qMax(4, rows + 4));

    QString sheetXml;
    sheetXml += QStringLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>");
    sheetXml += QStringLiteral("<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">");
    sheetXml += QStringLiteral("<dimension ref=\"%1\"/>").arg(dimension);
    sheetXml += QStringLiteral(
        "<sheetViews><sheetView tabSelected=\"1\" workbookViewId=\"0\">"
        "<pane ySplit=\"4\" topLeftCell=\"A5\" activePane=\"bottomLeft\" state=\"frozen\"/>"
        "<selection pane=\"bottomLeft\" activeCell=\"A5\" sqref=\"A5\"/>"
        "</sheetView></sheetViews>");
    sheetXml += QStringLiteral("<sheetFormatPr defaultRowHeight=\"15\"/>");
    sheetXml += QStringLiteral("<cols>%1</cols>").arg(colsXml);
    sheetXml += QStringLiteral("<sheetData>%1</sheetData>").arg(sheetData);
    sheetXml += QStringLiteral("<autoFilter ref=\"%1\"/>").arg(autoFilter);
    sheetXml += QStringLiteral(
        "<pageMargins left=\"0.4\" right=\"0.4\" top=\"0.5\" bottom=\"0.5\" header=\"0.2\" footer=\"0.2\"/>");
    sheetXml += QStringLiteral(
        "<pageSetup orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/>");
    sheetXml += QStringLiteral("</worksheet>");

    QString stylesXml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<numFmts count=\"1\"><numFmt numFmtId=\"164\" formatCode=\"#,##0.00\"/></numFmts>"
        "<fonts count=\"4\">"
        "<font><sz val=\"11\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"16\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><sz val=\"9\"/><color rgb=\"FF64748B\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "</fonts>"
        "<fills count=\"5\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF0F766E\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF0F172A\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFF1F5F9\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"2\">"
        "<border><left/><right/><top/><bottom/><diagonal/></border>"
        "<border><left style=\"thin\"><color rgb=\"FFE2E8F0\"/></left>"
        "<right style=\"thin\"><color rgb=\"FFE2E8F0\"/></right>"
        "<top style=\"thin\"><color rgb=\"FFE2E8F0\"/></top>"
        "<bottom style=\"thin\"><color rgb=\"FFE2E8F0\"/></bottom>"
        "<diagonal/></border>"
        "</borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"10\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"3\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\" shrinkToFit=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"0\" borderId=\"0\" xfId=\"0\" applyFont=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"right\" vertical=\"top\"/></xf>"
        "<xf numFmtId=\"3\" fontId=\"0\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"right\" vertical=\"top\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"4\" borderId=\"1\" xfId=\"0\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"top\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"164\" fontId=\"0\" fillId=\"4\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"right\" vertical=\"top\"/></xf>"
        "<xf numFmtId=\"3\" fontId=\"0\" fillId=\"4\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"right\" vertical=\"top\"/></xf>"
        "</cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "</styleSheet>");

    const QString safeSheet = sanitizeSheetName(sheetName);
    const QString workbookXml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"%1\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
        "<calcPr calcId=\"191029\" fullCalcOnLoad=\"1\"/>"
        "</workbook>").arg(xmlEscape(safeSheet));

    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QString coreXml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
        "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
        "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
        "<dc:title>%1</dc:title><dc:creator>Video Rental Lab 7-8</dc:creator>"
        "<cp:lastModifiedBy>Video Rental Admin</cp:lastModifiedBy>"
        "<dcterms:created xsi:type=\"dcterms:W3CDTF\">%2</dcterms:created>"
        "<dcterms:modified xsi:type=\"dcterms:W3CDTF\">%2</dcterms:modified>"
        "</cp:coreProperties>").arg(xmlEscape(title), now.toString(Qt::ISODate));

    const QString appXml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\" "
        "xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\">"
        "<Application>Video Rental Admin</Application><AppVersion>1.0</AppVersion>"
        "</Properties>");

    const QString contentTypes = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
        "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>"
        "</Types>");

    const QString rootRels = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/>"
        "</Relationships>");

    const QString workbookRels = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "</Relationships>");

    QVector<ZipEntry> entries = {
        {zipEntry(QStringLiteral("[Content_Types].xml")), contentTypes.toUtf8()},
        {zipEntry(QStringLiteral("_rels/.rels")), rootRels.toUtf8()},
        {zipEntry(QStringLiteral("docProps/core.xml")), coreXml.toUtf8()},
        {zipEntry(QStringLiteral("docProps/app.xml")), appXml.toUtf8()},
        {zipEntry(QStringLiteral("xl/workbook.xml")), workbookXml.toUtf8()},
        {zipEntry(QStringLiteral("xl/_rels/workbook.xml.rels")), workbookRels.toUtf8()},
        {zipEntry(QStringLiteral("xl/styles.xml")), stylesXml.toUtf8()},
        {zipEntry(QStringLiteral("xl/worksheets/sheet1.xml")), sheetXml.toUtf8()}
    };

    return writeZip(filePath, entries, error);
}
