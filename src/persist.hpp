#pragma once
#include "database.hpp"
#include <string>

namespace zydb {

// Save/load the entire database to a text file.
// Format (versioned):
// ZYDB1
// TABLE <name> <num_columns> <num_rows>
// <col_name> <type>
// ... (num_columns lines)
// <cell1>\t<cell2>\t... (num_rows lines), strings are quoted with " and internal " not escaped per project rules.
void save_db(const Database& db, const std::string& path);
void load_db(Database& db, const std::string& path);

} // namespace zydb
