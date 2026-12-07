#pragma once

#include <string>
#include <vector>

struct SheetData {
    std::wstring name = L"Экспорт";
    std::vector<std::wstring> headers;
    std::vector<std::vector<std::wstring>> rows;
    std::vector<std::vector<bool>> nulls;
};

bool WriteXlsx(const std::wstring &path, const SheetData &sheet, std::wstring &error);
