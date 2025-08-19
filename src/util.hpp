#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <cctype>
#include <stdexcept>

namespace zydb {

inline std::string trim(std::string_view sv) {
    size_t start = 0;
    while (start < sv.size() && std::isspace(static_cast<unsigned char>(sv[start]))) ++start;
    size_t end = sv.size();
    while (end > start && std::isspace(static_cast<unsigned char>(sv[end - 1]))) --end;
    return std::string(sv.substr(start, end - start));
}

inline bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    }
    return true;
}

inline std::vector<std::string> split_outside_quotes(std::string_view s, char delim) {
    std::vector<std::string> parts;
    std::string cur;
    bool in_quotes = false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"') {
            in_quotes = !in_quotes;
            cur.push_back(c);
        } else if (!in_quotes && c == delim) {
            parts.push_back(trim(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty()) parts.push_back(trim(cur));
    return parts;
}

inline std::vector<std::string> split_top_level(std::string_view s, char open='(', char close=')', char delim=',') {
    std::vector<std::string> parts;
    std::string cur;
    bool in_quotes = false;
    int depth = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"') { in_quotes = !in_quotes; cur.push_back(c); }
        else if (!in_quotes && c == open) { ++depth; cur.push_back(c); }
        else if (!in_quotes && c == close) { --depth; cur.push_back(c); }
        else if (!in_quotes && depth == 0 && c == delim) { parts.push_back(trim(cur)); cur.clear(); }
        else cur.push_back(c);
    }
    if (!cur.empty()) parts.push_back(trim(cur));
    return parts;
}

inline std::string unquote(std::string_view sv) {
    std::string s = trim(sv);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') {
        return s.substr(1, s.size()-2);
    }
    return s;
}

inline bool is_integer(std::string_view sv) {
    std::string s = trim(sv);
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') i = 1;
    if (i == s.size()) return false;
    for (; i < s.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    }
    return true;
}

inline long long to_integer(std::string_view sv) {
    try {
        size_t idx = 0;
        long long v = std::stoll(std::string(sv), &idx, 10);
        (void)idx; // we validated with is_integer before
        return v;
    } catch (...) {
        throw std::runtime_error("Invalid integer: " + std::string(sv));
    }
}

} // namespace zydb
