#pragma once
#include "database.hpp"
#include <string>
#include <vector>

namespace zydb {

// Split input stream into statements at semicolons outside quotes
std::vector<std::string> split_statements(const std::string& input);

// Parse a single statement (expects without trailing semicolon)
Statement parse_statement(const std::string& stmt);

} // namespace zydb
