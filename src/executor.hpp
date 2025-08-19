#pragma once
#include "database.hpp"
#include <string>

namespace zydb {

struct QueryResult {
    // For SELECT only
    std::vector<std::string> headers;
    std::vector<std::vector<std::string>> rows;
};

// Execute a single statement. For SELECT returns QueryResult, otherwise empty optional
std::optional<QueryResult> execute(Database& db, const Statement& s);

bool eval_condition(const Table& t, const std::vector<Cell>& row, const Condition& cond);

} // namespace zydb
