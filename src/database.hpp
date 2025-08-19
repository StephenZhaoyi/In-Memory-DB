#pragma once
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
#include <stdexcept>
#include <optional>

namespace zydb {

enum class ColType { Int, Str };

struct Column {
    std::string name;
    ColType type;
};

using Cell = std::variant<long long, std::string>;

struct Table {
    std::string name;
    std::vector<Column> columns;
    std::vector<std::vector<Cell>> rows;

    int column_index(const std::string& col) const {
        for (size_t i = 0; i < columns.size(); ++i) if (columns[i].name == col) return static_cast<int>(i);
        return -1;
    }

    std::vector<Cell> default_row() const {
        std::vector<Cell> r; r.reserve(columns.size());
        for (auto& c : columns) {
            if (c.type == ColType::Int) r.emplace_back(0LL);
            else r.emplace_back(std::string(""));
        }
        return r;
    }
};

struct Database {
    std::unordered_map<std::string, Table> tables;

    Table& get_table(const std::string& name) {
        auto it = tables.find(name);
        if (it == tables.end()) throw std::runtime_error("Unknown table: " + name);
        return it->second;
    }
    const Table& get_table(const std::string& name) const {
        auto it = tables.find(name);
        if (it == tables.end()) throw std::runtime_error("Unknown table: " + name);
        return it->second;
    }
};

// Statements
struct StmtCreateTable {
    std::string table;
    std::vector<Column> columns;
};

struct Value {
    // Either integer or string literal
    std::optional<long long> i;
    std::optional<std::string> s;
};

struct StmtInsert {
    std::string table;
    std::vector<std::string> target_columns; // may be empty meaning all columns
    std::vector<std::vector<Value>> values; // one vector per row
};

enum class CmpOp { EQ, NE, LT, LE, GT, GE };

struct Condition {
    std::string column;
    CmpOp op;
    Value value;
};

struct StmtDelete {
    std::string table;
    std::optional<Condition> where;
};

struct StmtUpdate {
    std::string table;
    std::vector<std::pair<std::string, Value>> set;
    std::optional<Condition> where;
};

struct StmtSelect {
    std::string table;
    std::vector<std::string> columns; // if empty means "*"
    std::optional<Condition> where;
};

struct StmtSelectJoin {
    // SELECT cols FROM t1 INNER JOIN t2 ON t1.c = t2.d
    // columns may contain qualified names t1.col or t2.col
    std::vector<std::string> columns; // if empty means all from both
    std::string left_table;
    std::string right_table;
    // join condition: left_col == right_col (only equality needed)
    std::string left_col;
    std::string right_col;
};

using Statement = std::variant<StmtCreateTable, StmtInsert, StmtDelete, StmtUpdate, StmtSelect, StmtSelectJoin>;

} // namespace zydb
