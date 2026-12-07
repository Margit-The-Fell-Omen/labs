#include "xlsx.h"
#include "util.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <vector>

namespace {

struct ZipEntry {
    std::string name;
    std::string data;
    uint32_t crc = 0;
    uint32_t offset = 0;
};

uint32_t Crc32(const std::string &data)
{
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int bit = 0; bit < 8; ++bit)
                c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        ready = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char ch : data)
        crc = table[(crc ^ ch) & 0xFFu] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

void Append16(std::vector<uint8_t> &out, uint16_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
}

void Append32(std::vector<uint8_t> &out, uint32_t value)
{
    out.push_back(static_cast<uint8_t>(value & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((value >> 24) & 0xFF));
}

void AppendBytes(std::vector<uint8_t> &out, const std::string &data)
{
    out.insert(out.end(), data.begin(), data.end());
}

std::wstring ColumnLetters(size_t index)
{
    std::wstring result;
    size_t value = index + 1;
    while (value > 0) {
        size_t remainder = (value - 1) % 26;
        result.insert(result.begin(), static_cast<wchar_t>(L'A' + remainder));
        value = (value - 1) / 26;
    }
    return result;
}

std::wstring SanitizeSheetName(const std::wstring &name)
{
    std::wstring result;
    for (wchar_t ch : name) {
        if (std::wcschr(L"[]:*?/\\", ch) != nullptr)
            result.push_back(L'_');
        else
            result.push_back(ch);
    }
    result = Trim(result);
    if (result.empty())
        result = L"Экспорт";
    return result.substr(0, 31);
}

bool IsNumericCell(const std::wstring &text)
{
    if (text.empty())
        return false;
    std::wstring value = text;
    value.erase(std::remove(value.begin(), value.end(), L' '), value.end());
    if (value.empty())
        return false;
    // Сохраняем ведущие нули (почтовые индексы, коды) как текст.
    if (value.size() > 1 && value[0] == L'0' && value[1] != L'.' && value[1] != L',')
        return false;
    if (value[0] == L'+')
        return false;
    wchar_t *end = nullptr;
    std::wcstod(value.c_str(), &end);
    return end != value.c_str() && *end == L'\0';
}

bool IsDateCell(const std::wstring &text)
{
    if (text.size() != 10)
        return false;
    return text[4] == L'-' && text[7] == L'-' && IsValidDate(text);
}

std::wstring NormalizeNumeric(const std::wstring &text)
{
    std::wstring value = text;
    value.erase(std::remove(value.begin(), value.end(), L' '), value.end());
    std::replace(value.begin(), value.end(), L',', L'.');
    return value;
}

std::string BuildWorkbook(const std::wstring &sheetName)
{
    std::string name = WideToUtf8(XmlEscape(SanitizeSheetName(sheetName)));
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
        "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
        "<sheets><sheet name=\"" + name + "\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
        "</workbook>";
}

std::string BuildContentTypes()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/xl/workbook.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml\"/>"
        "<Override PartName=\"/xl/worksheets/sheet1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml\"/>"
        "<Override PartName=\"/xl/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml\"/>"
        "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
        "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>"
        "</Types>";
}

std::string BuildRootRels()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"xl/workbook.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/>"
        "</Relationships>";
}

std::string BuildWorkbookRels()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" Target=\"worksheets/sheet1.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "</Relationships>";
}

std::string BuildStyles()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
        "<fonts count=\"4\">"
        "<font><sz val=\"11\"/><color rgb=\"FF1F2937\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"11\"/><color rgb=\"FFFFFFFF\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><sz val=\"10\"/><color rgb=\"FF1F2937\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "<font><b/><sz val=\"10\"/><color rgb=\"FF1F2937\"/><name val=\"Calibri\"/><family val=\"2\"/></font>"
        "</fonts>"
        "<fills count=\"4\">"
        "<fill><patternFill patternType=\"none\"/></fill>"
        "<fill><patternFill patternType=\"gray125\"/></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF1F4E78\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "<fill><patternFill patternType=\"solid\"><fgColor rgb=\"FFEAF1F8\"/><bgColor indexed=\"64\"/></patternFill></fill>"
        "</fills>"
        "<borders count=\"2\">"
        "<border><left/><right/><top/><bottom/><diagonal/></border>"
        "<border><left style=\"thin\"><color rgb=\"FFD5DEE9\"/></left>"
        "<right style=\"thin\"><color rgb=\"FFD5DEE9\"/></right>"
        "<top style=\"thin\"><color rgb=\"FFD5DEE9\"/></top>"
        "<bottom style=\"thin\"><color rgb=\"FFD5DEE9\"/></bottom><diagonal/></border>"
        "</borders>"
        "<cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
        "<cellXfs count=\"6\">"
        "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\" xfId=\"0\"/>"
        "<xf numFmtId=\"0\" fontId=\"1\" fillId=\"2\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment horizontal=\"center\" vertical=\"center\" wrapText=\"1\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\"/></xf>"
        "<xf numFmtId=\"4\" fontId=\"2\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyNumberFormat=\"1\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\" horizontal=\"right\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"2\" fillId=\"0\" borderId=\"1\" xfId=\"0\" applyBorder=\"1\" applyAlignment=\"1\"><alignment vertical=\"center\" horizontal=\"center\"/></xf>"
        "<xf numFmtId=\"0\" fontId=\"3\" fillId=\"3\" borderId=\"1\" xfId=\"0\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\"/>"
        "</cellXfs>"
        "<cellStyles count=\"1\"><cellStyle name=\"Normal\" xfId=\"0\" builtinId=\"0\"/></cellStyles>"
        "<dxfs count=\"0\"/>"
        "<tableStyles count=\"0\" defaultTableStyle=\"TableStyleMedium2\" defaultPivotStyle=\"PivotStyleLight16\"/>"
        "</styleSheet>";
}

std::string BuildSheetXml(const SheetData &sheet)
{
    size_t columnCount = sheet.headers.size();
    size_t rowCount = sheet.rows.size();
    for (const auto &row : sheet.rows)
        columnCount = std::max(columnCount, row.size());
    if (columnCount == 0) {
        columnCount = 1;
    }

    std::vector<size_t> widths(columnCount, 10);
    for (size_t c = 0; c < sheet.headers.size(); ++c)
        widths[c] = std::max(widths[c], sheet.headers[c].size() + 4);
    for (size_t r = 0; r < rowCount && r < 400; ++r) {
        for (size_t c = 0; c < sheet.rows[r].size(); ++c) {
            size_t len = sheet.rows[r][c].size();
            if (r < sheet.nulls.size() && c < sheet.nulls[r].size() && sheet.nulls[r][c])
                len = 4;
            widths[c] = std::max(widths[c], std::min<size_t>(len + 2, 52));
        }
    }

    std::string xml;
    xml.reserve(4096 + rowCount * columnCount * 40);
    xml += "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";
    xml += "<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">";
    xml += "<dimension ref=\"A1:" + WideToUtf8(ColumnLetters(columnCount - 1)) +
           std::to_string(rowCount + 1) + "\"/>";
    xml += "<sheetViews><sheetView tabSelected=\"1\" workbookViewId=\"0\">";
    xml += "<pane ySplit=\"1\" topLeftCell=\"A2\" activePane=\"bottomLeft\" state=\"frozen\"/>";
    xml += "<selection pane=\"bottomLeft\" activeCell=\"A2\" sqref=\"A2\"/>";
    xml += "</sheetView></sheetViews>";
    xml += "<sheetFormatPr defaultRowHeight=\"18\"/>";
    xml += "<cols>";
    for (size_t c = 0; c < columnCount; ++c) {
        double width = static_cast<double>(std::min<size_t>(widths[c], 48)) * 1.05 + 2.0;
        if (width < 10.0) width = 10.0;
        char number[32];
        std::snprintf(number, sizeof(number), "%.1f", width);
        xml += "<col min=\"" + std::to_string(c + 1) + "\" max=\"" +
               std::to_string(c + 1) + "\" width=\"" + number +
               "\" customWidth=\"1\"/>";
    }
    xml += "</cols><sheetData>";

    // Заголовок
    xml += "<row r=\"1\" ht=\"30\" customHeight=\"1\">";
    for (size_t c = 0; c < columnCount; ++c) {
        std::wstring header = c < sheet.headers.size() ? sheet.headers[c] : L"";
        xml += "<c r=\"" + WideToUtf8(ColumnLetters(c)) + "1\" s=\"1\" t=\"inlineStr\"><is><t>" +
               WideToUtf8(XmlEscape(header)) + "</t></is></c>";
    }
    xml += "</row>";

    for (size_t r = 0; r < rowCount; ++r) {
        xml += "<row r=\"" + std::to_string(r + 2) + "\" ht=\"18\" customHeight=\"1\">";
        for (size_t c = 0; c < columnCount; ++c) {
            bool isNull = false;
            std::wstring value;
            if (c < sheet.rows[r].size())
                value = sheet.rows[r][c];
            if (r < sheet.nulls.size() && c < sheet.nulls[r].size())
                isNull = sheet.nulls[r][c];
            std::string ref = WideToUtf8(ColumnLetters(c)) + std::to_string(r + 2);
            if (isNull || value.empty()) {
                xml += "<c r=\"" + ref + "\" s=\"2\"/>";
                continue;
            }
            if (IsNumericCell(value)) {
                bool decimal = value.find(L'.') != std::wstring::npos ||
                               value.find(L',') != std::wstring::npos;
                xml += "<c r=\"" + ref + "\" s=\"" + (decimal ? "3" : "2") + "\"><v>" +
                       WideToUtf8(NormalizeNumeric(value)) + "</v></c>";
            } else {
                int style = IsDateCell(value) ? 4 : 2;
                xml += "<c r=\"" + ref + "\" s=\"" + std::to_string(style) +
                       "\" t=\"inlineStr\"><is><t>" + WideToUtf8(XmlEscape(value)) +
                       "</t></is></c>";
            }
        }
        xml += "</row>";
    }

    xml += "</sheetData>";
    xml += "<autoFilter ref=\"A1:" + WideToUtf8(ColumnLetters(columnCount - 1)) +
           std::to_string(rowCount + 1) + "\"/>";
    xml += "<pageMargins left=\"0.4\" right=\"0.4\" top=\"0.5\" bottom=\"0.5\" header=\"0.2\" footer=\"0.2\"/>";
    xml += "<pageSetup orientation=\"landscape\" fitToWidth=\"1\" fitToHeight=\"0\"/>";
    xml += "</worksheet>";
    return xml;
}

std::string BuildCoreProperties()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
        "xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" "
        "xmlns:dcmitype=\"http://purl.org/dc/dcmitype/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\">"
        "<dc:title>Экспорт tax_administration</dc:title>"
        "<dc:creator>Tax Administration Lab 7-8</dc:creator>"
        "<cp:lastModifiedBy>Tax Administration Lab 7-8</cp:lastModifiedBy>"
        "<dcterms:created xsi:type=\"dcterms:W3CDTF\">2026-01-01T00:00:00Z</dcterms:created>"
        "</cp:coreProperties>";
}

std::string BuildAppProperties()
{
    return
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\" "
        "xmlns:vt=\"http://schemas.openxmlformats.org/officeDocument/2006/docPropsVTypes\">"
        "<Application>Tax Administration</Application>"
        "<DocSecurity>0</DocSecurity><ScaleCrop>false</ScaleCrop>"
        "<HeadingPairs><vt:vector size=\"2\" baseType=\"variant\">"
        "<vt:variant><vt:lpstr>Рабочие листы</vt:lpstr></vt:variant>"
        "<vt:variant><vt:i4>1</vt:i4></vt:variant></vt:vector></HeadingPairs>"
        "<TitlesOfParts><vt:vector size=\"1\" baseType=\"lpstr\"><vt:lpstr>Экспорт</vt:lpstr></vt:vector></TitlesOfParts>"
        "</Properties>";
}

bool WriteFileBytes(const std::wstring &path, const std::vector<uint8_t> &bytes,
                    std::wstring &error)
{
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                              CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = L"Не удалось создать файл: " + path;
        return false;
    }
    DWORD written = 0;
    const uint8_t *data = bytes.data();
    size_t remaining = bytes.size();
    while (remaining > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(remaining, 1u << 20));
        if (!WriteFile(file, data, chunk, &written, nullptr)) {
            CloseHandle(file);
            error = L"Ошибка записи файла: " + path;
            return false;
        }
        data += written;
        remaining -= written;
    }
    CloseHandle(file);
    return true;
}

bool WriteZip(const std::wstring &path, std::vector<ZipEntry> &entries,
              std::wstring &error)
{
    SYSTEMTIME st;
    GetLocalTime(&st);
    uint16_t dosTime = static_cast<uint16_t>((st.wHour << 11) | (st.wMinute << 5) |
                                             (st.wSecond / 2));
    uint16_t dosDate = static_cast<uint16_t>(((st.wYear - 1980) << 9) |
                                             (st.wMonth << 5) | st.wDay);

    std::vector<uint8_t> output;
    output.reserve(512 * 1024);
    std::vector<uint8_t> central;

    for (ZipEntry &entry : entries) {
        entry.crc = Crc32(entry.data);
        entry.offset = static_cast<uint32_t>(output.size());

        Append32(output, 0x04034B50u);
        Append16(output, 20);
        Append16(output, 0x0800);
        Append16(output, 0);
        Append16(output, dosTime);
        Append16(output, dosDate);
        Append32(output, entry.crc);
        Append32(output, static_cast<uint32_t>(entry.data.size()));
        Append32(output, static_cast<uint32_t>(entry.data.size()));
        Append16(output, static_cast<uint16_t>(entry.name.size()));
        Append16(output, 0);
        AppendBytes(output, entry.name);
        AppendBytes(output, entry.data);

        Append32(central, 0x02014B50u);
        Append16(central, 20);
        Append16(central, 20);
        Append16(central, 0x0800);
        Append16(central, 0);
        Append16(central, dosTime);
        Append16(central, dosDate);
        Append32(central, entry.crc);
        Append32(central, static_cast<uint32_t>(entry.data.size()));
        Append32(central, static_cast<uint32_t>(entry.data.size()));
        Append16(central, static_cast<uint16_t>(entry.name.size()));
        Append16(central, 0);
        Append16(central, 0);
        Append16(central, 0);
        Append16(central, 0);
        Append32(central, 0);
        Append32(central, entry.offset);
        AppendBytes(central, entry.name);
    }

    uint32_t centralOffset = static_cast<uint32_t>(output.size());
    output.insert(output.end(), central.begin(), central.end());

    Append32(output, 0x06054B50u);
    Append16(output, 0);
    Append16(output, 0);
    Append16(output, static_cast<uint16_t>(entries.size()));
    Append16(output, static_cast<uint16_t>(entries.size()));
    Append32(output, static_cast<uint32_t>(central.size()));
    Append32(output, centralOffset);
    Append16(output, 0);

    return WriteFileBytes(path, output, error);
}

} // namespace

bool WriteXlsx(const std::wstring &path, const SheetData &sheet, std::wstring &error)
{
    error.clear();
    if (sheet.headers.empty()) {
        error = L"Нет данных для экспорта.";
        return false;
    }

    std::vector<ZipEntry> entries;
    entries.push_back({"[Content_Types].xml", BuildContentTypes()});
    entries.push_back({"_rels/.rels", BuildRootRels()});
    entries.push_back({"docProps/core.xml", BuildCoreProperties()});
    entries.push_back({"docProps/app.xml", BuildAppProperties()});
    entries.push_back({"xl/workbook.xml", BuildWorkbook(sheet.name)});
    entries.push_back({"xl/_rels/workbook.xml.rels", BuildWorkbookRels()});
    entries.push_back({"xl/styles.xml", BuildStyles()});
    entries.push_back({"xl/worksheets/sheet1.xml", BuildSheetXml(sheet)});
    return WriteZip(path, entries, error);
}
