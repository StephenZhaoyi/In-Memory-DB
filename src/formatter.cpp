#include "formatter.hpp"
#include <sstream>
#include <algorithm>

namespace zydb {

static std::string csv_escape(const std::string& s) {
    bool need_quotes = s.find_first_of(",\n\r\"") != std::string::npos;
    std::string out = s;
    size_t pos = 0;
    while ((pos = out.find('"', pos)) != std::string::npos) { out.insert(pos, 1, '"'); pos += 2; }
    if (need_quotes) return '"' + out + '"';
    return out;
}

std::string to_csv(const QueryResult& r) {
    std::ostringstream oss;
    for (size_t i = 0; i < r.headers.size(); ++i) {
        if (i) oss << ',';
        oss << csv_escape(r.headers[i]);
    }
    oss << '\n';
    for (const auto& row : r.rows) {
        for (size_t i = 0; i < row.size(); ++i) {
            if (i) oss << ',';
            oss << csv_escape(row[i]);
        }
        oss << '\n';
    }
    return oss.str();
}

std::string to_ascii_table(const QueryResult& r) {
    std::vector<size_t> widths(r.headers.size(), 0);
    for (size_t i = 0; i < r.headers.size(); ++i) widths[i] = std::max(widths[i], r.headers[i].size());
    for (const auto& row : r.rows) for (size_t i = 0; i < row.size(); ++i) widths[i] = std::max(widths[i], row[i].size());

    auto border = [&]() {
        std::string b = "+";
        for (size_t w : widths) b += std::string(w + 2, '-') + "+";
        return b + "\n";
    };

    auto pad = [](const std::string& s, size_t w) { return s + std::string(w - s.size(), ' '); };

    std::ostringstream oss;
    oss << border();
    oss << "|";
    for (size_t i = 0; i < r.headers.size(); ++i) oss << ' ' << pad(r.headers[i], widths[i]) << ' ' << "|";
    oss << "\n" << border();
    for (const auto& row : r.rows) {
        oss << "|";
        for (size_t i = 0; i < row.size(); ++i) oss << ' ' << pad(row[i], widths[i]) << ' ' << "|";
        oss << "\n" << border();
    }
    return oss.str();
}

} // namespace zydb
