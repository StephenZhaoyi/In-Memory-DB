#pragma once
#include "executor.hpp"
#include <string>

namespace zydb {

enum class OutputFormat { CSV, ASCII };

std::string to_csv(const QueryResult& r);
std::string to_ascii_table(const QueryResult& r);

} // namespace zydb
