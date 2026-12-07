#pragma once

#include "db.h"

#include <string>
#include <vector>

struct TableInfo {
    std::wstring schema;
    std::wstring name;
    std::wstring title;
    std::wstring description;
};

struct ColumnInfo {
    std::wstring name;
    std::wstring dataType;
    std::wstring udtName;
    bool nullable = true;
    bool primaryKey = false;
    bool autoIncrement = false;
    std::wstring defaultValue;
    std::wstring label;
};

struct TableSchema {
    TableInfo table;
    std::vector<ColumnInfo> columns;
    std::vector<size_t> primaryKeyColumns;

    const ColumnInfo *find(const std::wstring &name) const
    {
        for (const auto &column : columns)
            if (column.name == name)
                return &column;
        return nullptr;
    }
};

enum class QueryGroup {
    Lab5,
    Lab6,
    Extra
};

struct QueryInfo {
    QueryGroup group;
    std::wstring title;
    std::wstring description;
    std::string sql;
};

const std::vector<TableInfo> &CatalogTables();
const std::vector<QueryInfo> &CatalogQueries();
const TableInfo &CatalogTable(size_t index);
std::wstring QueryGroupTitle(QueryGroup group);
std::wstring ColumnLabel(const std::wstring &table, const std::wstring &column);
TableSchema LoadTableSchema(PgDatabase &database, const TableInfo &table);
std::wstring TableHeaderLabel(const ColumnInfo &column);
