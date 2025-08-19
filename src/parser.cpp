#include "parser.hpp"
#include "util.hpp"
#include <sstream>
#include <regex>
#include <stdexcept>

namespace zydb {

std::vector<std::string> split_statements(const std::string& input) {
    std::vector<std::string> stmts;
    std::string cur;
    bool in_quotes = false;
    for (char c : input) {
        if (c == '"') { in_quotes = !in_quotes; cur.push_back(c); }
        else if (!in_quotes && c == ';') { auto t = trim(cur); if (!t.empty()) stmts.push_back(t); cur.clear(); }
        else cur.push_back(c);
    }
    auto t = trim(cur);
    if (!t.empty()) throw std::runtime_error("Missing semicolon at end of input");
    return stmts;
}

static Value parse_value(const std::string& token) {
    Value v;
    if (token.size() >= 2 && token.front() == '"' && token.back() == '"') {
        v.s = unquote(token);
    } else if (is_integer(token)) {
        v.i = to_integer(token);
    } else {
        throw std::runtime_error("Invalid value: " + token);
    }
    return v;
}

static CmpOp parse_cmp(const std::string& op) {
    if (op == "=") return CmpOp::EQ;
    if (op == "!=") return CmpOp::NE;
    if (op == "<") return CmpOp::LT;
    if (op == "<=") return CmpOp::LE;
    if (op == ">") return CmpOp::GT;
    if (op == ">=") return CmpOp::GE;
    throw std::runtime_error("Unsupported comparison operator: " + op);
}

static std::vector<std::string> parse_id_list(const std::string& inside_paren) {
    auto items = split_outside_quotes(inside_paren, ',');
    for (auto& i : items) {
        if (i.empty()) throw std::runtime_error("Empty identifier in list");
    }
    return items;
}

Statement parse_statement(const std::string& stmt_in) {
    std::string stmt = trim(stmt_in);
    // Be lenient: accept a trailing semicolon (common when calling directly)
    if (!stmt.empty() && stmt.back() == ';') {
        stmt.pop_back();
        stmt = trim(stmt);
    }
    if (stmt.rfind("CREATE TABLE", 0) == 0) {
        // CREATE TABLE table (col type, ...) 
        auto rest = trim(stmt.substr(std::string("CREATE TABLE").size()));
        auto lp = rest.find('(');
        auto rp = rest.rfind(')');
        if (lp == std::string::npos || rp == std::string::npos || rp < lp) throw std::runtime_error("Invalid CREATE TABLE syntax");
        std::string table = trim(rest.substr(0, lp));
        std::string cols = rest.substr(lp + 1, rp - lp - 1);
        auto parts = split_outside_quotes(cols, ',');
        std::vector<Column> columns;
        for (auto& p : parts) {
            auto sp = split_outside_quotes(p, ' ');
            if (sp.size() != 2) throw std::runtime_error("Invalid column spec: " + p);
            ColType t;
            if (sp[1] == "int") t = ColType::Int;
            else if (sp[1] == "str") t = ColType::Str;
            else throw std::runtime_error("Unknown type: " + sp[1]);
            columns.push_back({sp[0], t});
        }
        return StmtCreateTable{table, columns};
    } else if (stmt.rfind("INSERT INTO", 0) == 0) {
        // INSERT INTO table (col, ...) VALUES (..), (..)
        auto rest = trim(stmt.substr(std::string("INSERT INTO").size()));
        // table and optional column list
        size_t pos_lp = rest.find('(');
        size_t pos_values = rest.find("VALUES");
        if (pos_values == std::string::npos) throw std::runtime_error("Missing VALUES in INSERT");
        std::string table;
        std::vector<std::string> target_columns;
        if (pos_lp != std::string::npos && pos_lp < pos_values) {
            table = trim(rest.substr(0, pos_lp));
            size_t pos_rp = rest.find(')', pos_lp);
            if (pos_rp == std::string::npos) throw std::runtime_error("Invalid column list in INSERT");
            auto inside = rest.substr(pos_lp + 1, pos_rp - pos_lp - 1);
            target_columns = parse_id_list(inside);
            rest = trim(rest.substr(pos_rp + 1));
        } else {
            auto before_values = trim(rest.substr(0, pos_values));
            table = trim(before_values);
            rest = trim(rest.substr(pos_values));
        }
        if (rest.rfind("VALUES", 0) != 0) throw std::runtime_error("Invalid INSERT VALUES section");
        rest = trim(rest.substr(std::string("VALUES").size()));
        // parse tuples: (..), (..)
        std::vector<std::vector<Value>> rows;
        while (!rest.empty()) {
            if (rest.front() != '(') throw std::runtime_error("Expected ( in VALUES");
            int depth = 0; bool inq = false; size_t i = 0; std::vector<std::string> tokens; std::string cur;
            for (; i < rest.size(); ++i) {
                char c = rest[i];
                if (c == '"') { inq = !inq; cur.push_back(c); }
                else if (!inq && c == '(') { depth++; if (depth>1) cur.push_back(c); }
                else if (!inq && c == ')') { depth--; if (depth==0) { tokens.push_back(trim(cur)); cur.clear(); ++i; break; } else cur.push_back(c); }
                else if (!inq && depth==1 && c == ',') { tokens.push_back(trim(cur)); cur.clear(); }
                else cur.push_back(c);
            }
            if (depth != 0) throw std::runtime_error("Unbalanced parentheses in VALUES");
            std::vector<Value> row;
            for (auto& tkn : tokens) row.push_back(parse_value(tkn));
            rows.push_back(std::move(row));
            rest = trim(rest.substr(i));
            if (!rest.empty()) {
                if (rest.front() == ',') rest = trim(rest.substr(1));
                else throw std::runtime_error("Expected , between tuples in VALUES");
            }
        }
        return StmtInsert{table, target_columns, rows};
    } else if (stmt.rfind("DELETE FROM", 0) == 0) {
        auto rest = trim(stmt.substr(std::string("DELETE FROM").size()));
        // table [WHERE ...]
        auto pos_where = rest.find("WHERE");
        std::string table = trim(pos_where==std::string::npos ? rest : rest.substr(0,pos_where));
        std::optional<Condition> cond;
        if (pos_where != std::string::npos) {
            std::string w = trim(rest.substr(pos_where + 5));
            // col op value
            std::regex rgx(R"(^([A-Za-z_][A-Za-z0-9_]*)\s*(=|!=|<=|>=|<|>)\s*(.+)$)");
            std::smatch m;
            if (!std::regex_match(w, m, rgx)) throw std::runtime_error("Invalid WHERE clause");
            cond = Condition{m[1], parse_cmp(m[2]), parse_value(trim(std::string(m[3])))};
        }
        return StmtDelete{table, cond};
    } else if (stmt.rfind("UPDATE", 0) == 0) {
        auto rest = trim(stmt.substr(std::string("UPDATE").size()));
        auto pos_set = rest.find("SET");
        if (pos_set == std::string::npos) throw std::runtime_error("UPDATE missing SET");
        std::string table = trim(rest.substr(0, pos_set));
        rest = trim(rest.substr(pos_set + 3));
        auto pos_where = rest.find("WHERE");
        std::string set_part = trim(pos_where==std::string::npos ? rest : rest.substr(0,pos_where));
        std::optional<Condition> cond;
        if (pos_where != std::string::npos) {
            std::string w = trim(rest.substr(pos_where + 5));
            std::regex rgx(R"(^([A-Za-z_][A-Za-z0-9_]*)\s*(=|!=|<=|>=|<|>)\s*(.+)$)");
            std::smatch m;
            if (!std::regex_match(w, m, rgx)) throw std::runtime_error("Invalid WHERE clause");
            cond = Condition{m[1], parse_cmp(m[2]), parse_value(trim(std::string(m[3])))};
        }
        // parse set list: col = value, col2 = value2
        std::vector<std::pair<std::string, Value>> sets;
        for (auto& item : split_outside_quotes(set_part, ',')) {
            auto eqpos = item.find('=');
            if (eqpos == std::string::npos) throw std::runtime_error("Invalid SET item: " + item);
            std::string col = trim(item.substr(0, eqpos));
            std::string val = trim(item.substr(eqpos+1));
            sets.emplace_back(col, parse_value(val));
        }
        return StmtUpdate{table, sets, cond};
    } else if (stmt.rfind("SELECT", 0) == 0) {
        auto rest = trim(stmt.substr(std::string("SELECT").size()));
        auto pos_from = rest.find("FROM");
        if (pos_from == std::string::npos) throw std::runtime_error("SELECT missing FROM");
        std::string cols_part = trim(rest.substr(0, pos_from));
        rest = trim(rest.substr(pos_from + 4));
        // Check for INNER JOIN
        auto pos_join = rest.find("INNER JOIN");
        if (pos_join != std::string::npos) {
            std::string left_table = trim(rest.substr(0, pos_join));
            auto after_join = trim(rest.substr(pos_join + std::string("INNER JOIN").size()));
            auto pos_on = after_join.find("ON");
            if (pos_on == std::string::npos) throw std::runtime_error("JOIN missing ON");
            std::string right_table = trim(after_join.substr(0, pos_on));
            std::string on_part = trim(after_join.substr(pos_on + 2));
            // Expect t1.col = t2.col (only equality)
            std::regex onrgx(R"(^([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)\s*=\s*([A-Za-z_][A-Za-z0-9_]*)\.([A-Za-z_][A-Za-z0-9_]*)$)");
            std::smatch m;
            if (!std::regex_match(on_part, m, onrgx)) throw std::runtime_error("Invalid JOIN ON clause");
            // columns
            std::vector<std::string> columns;
            if (cols_part != "*") columns = split_outside_quotes(cols_part, ',');
            return StmtSelectJoin{columns, left_table, right_table, std::string(m[2]), std::string(m[4])};
        } else {
            auto pos_where = rest.find("WHERE");
            std::string table = trim(pos_where==std::string::npos ? rest : rest.substr(0,pos_where));
            std::optional<Condition> cond;
            if (pos_where != std::string::npos) {
                std::string w = trim(rest.substr(pos_where + 5));
                std::regex rgx(R"(^([A-Za-z_][A-Za-z0-9_]*)\s*(=|!=|<=|>=|<|>)\s*(.+)$)");
                std::smatch m2;
                if (!std::regex_match(w, m2, rgx)) throw std::runtime_error("Invalid WHERE clause");
                cond = Condition{m2[1], parse_cmp(m2[2]), parse_value(trim(std::string(m2[3])))};
            }
            std::vector<std::string> columns;
            if (cols_part == "*") {
                // empty vector denotes all
            } else {
                columns = split_outside_quotes(cols_part, ',');
            }
            return StmtSelect{table, columns, cond};
        }
    }

    throw std::runtime_error("Unknown statement: " + stmt);
}

} // namespace zydb
