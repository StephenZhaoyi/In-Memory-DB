#include "executor.hpp"
#include "util.hpp"
#include <stdexcept>

namespace zydb {

static std::string cell_to_string(const Cell& c) {
    if (std::holds_alternative<long long>(c)) return std::to_string(std::get<long long>(c));
    return std::get<std::string>(c);
}

bool eval_condition(const Table& t, const std::vector<Cell>& row, const Condition& cond) {
    int idx = t.column_index(cond.column);
    if (idx < 0) throw std::runtime_error("Unknown column in WHERE: " + cond.column);
    const Cell& c = row[static_cast<size_t>(idx)];
    if (std::holds_alternative<long long>(c)) {
        long long lv = std::get<long long>(c);
        if (cond.value.i.has_value()) {
            long long rv = cond.value.i.value();
            switch (cond.op) {
                case CmpOp::EQ: return lv == rv;
                case CmpOp::NE: return lv != rv;
                case CmpOp::LT: return lv < rv;
                case CmpOp::LE: return lv <= rv;
                case CmpOp::GT: return lv > rv;
                case CmpOp::GE: return lv >= rv;
            }
        } else if (cond.value.s.has_value()) {
            // comparing int with string -> false except != which is true
            switch (cond.op) {
                case CmpOp::EQ: return false;
                case CmpOp::NE: return true;
                case CmpOp::LT: return false;
                case CmpOp::LE: return false;
                case CmpOp::GT: return false;
                case CmpOp::GE: return false;
            }
        }
    } else {
        const std::string& ls = std::get<std::string>(c);
        if (cond.value.s.has_value()) {
            const std::string& rs = cond.value.s.value();
            switch (cond.op) {
                case CmpOp::EQ: return ls == rs;
                case CmpOp::NE: return ls != rs;
                case CmpOp::LT: return ls < rs;
                case CmpOp::LE: return ls <= rs;
                case CmpOp::GT: return ls > rs;
                case CmpOp::GE: return ls >= rs;
            }
        } else if (cond.value.i.has_value()) {
            // comparing str with int -> false except != which is true
            switch (cond.op) {
                case CmpOp::EQ: return false;
                case CmpOp::NE: return true;
                case CmpOp::LT: return false;
                case CmpOp::LE: return false;
                case CmpOp::GT: return false;
                case CmpOp::GE: return false;
            }
        }
    }
    return false;
}

std::optional<QueryResult> execute(Database& db, const Statement& s) {
    if (std::holds_alternative<StmtCreateTable>(s)) {
        const auto& st = std::get<StmtCreateTable>(s);
        if (db.tables.count(st.table)) throw std::runtime_error("Table already exists: " + st.table);
        Table t; t.name = st.table; t.columns = st.columns; db.tables.emplace(st.table, std::move(t));
        return std::nullopt;
    }
    if (std::holds_alternative<StmtInsert>(s)) {
        const auto& st = std::get<StmtInsert>(s);
        Table& t = db.get_table(st.table);
        // Determine column mapping
        std::vector<int> idxs;
        if (!st.target_columns.empty()) {
            for (auto& col : st.target_columns) {
                int idx = t.column_index(col);
                if (idx < 0) throw std::runtime_error("Unknown column in INSERT: " + col);
                idxs.push_back(idx);
            }
        }
        for (const auto& rowvals : st.values) {
            auto row = t.default_row();
            if (st.target_columns.empty()) {
                if (rowvals.size() != t.columns.size()) throw std::runtime_error("INSERT values count mismatch");
                for (size_t i = 0; i < rowvals.size(); ++i) {
                    const auto& v = rowvals[i];
                    if (t.columns[i].type == ColType::Int) {
                        if (!v.i.has_value()) throw std::runtime_error("Type mismatch: expected int");
                        row[i] = v.i.value();
                    } else {
                        if (!v.s.has_value()) throw std::runtime_error("Type mismatch: expected str");
                        row[i] = v.s.value();
                    }
                }
            } else {
                if (rowvals.size() != idxs.size()) throw std::runtime_error("INSERT values count mismatch");
                for (size_t k = 0; k < idxs.size(); ++k) {
                    size_t i = static_cast<size_t>(idxs[k]);
                    const auto& v = rowvals[k];
                    if (t.columns[i].type == ColType::Int) {
                        if (!v.i.has_value()) throw std::runtime_error("Type mismatch: expected int");
                        row[i] = v.i.value();
                    } else {
                        if (!v.s.has_value()) throw std::runtime_error("Type mismatch: expected str");
                        row[i] = v.s.value();
                    }
                }
            }
            t.rows.push_back(std::move(row));
        }
        return std::nullopt;
    }
    if (std::holds_alternative<StmtDelete>(s)) {
        const auto& st = std::get<StmtDelete>(s);
        Table& t = db.get_table(st.table);
        if (!st.where.has_value()) {
            t.rows.clear();
        } else {
            auto& cond = st.where.value();
            std::vector<std::vector<Cell>> kept;
            kept.reserve(t.rows.size());
            for (auto& r : t.rows) if (!eval_condition(t, r, cond)) kept.push_back(std::move(r));
            t.rows.swap(kept);
        }
        return std::nullopt;
    }
    if (std::holds_alternative<StmtUpdate>(s)) {
        const auto& st = std::get<StmtUpdate>(s);
        Table& t = db.get_table(st.table);
        for (auto& r : t.rows) {
            if (!st.where.has_value() || eval_condition(t, r, st.where.value())) {
                for (auto& [col, v] : st.set) {
                    int idx = t.column_index(col);
                    if (idx < 0) throw std::runtime_error("Unknown column in UPDATE: " + col);
                    if (t.columns[idx].type == ColType::Int) {
                        if (!v.i.has_value()) throw std::runtime_error("Type mismatch: expected int");
                        r[static_cast<size_t>(idx)] = v.i.value();
                    } else {
                        if (!v.s.has_value()) throw std::runtime_error("Type mismatch: expected str");
                        r[static_cast<size_t>(idx)] = v.s.value();
                    }
                }
            }
        }
        return std::nullopt;
    }
    if (std::holds_alternative<StmtSelect>(s)) {
        const auto& st = std::get<StmtSelect>(s);
        const Table& t = db.get_table(st.table);
        std::vector<int> cols;
        std::vector<std::string> headers;
        if (st.columns.empty()) {
            for (size_t i = 0; i < t.columns.size(); ++i) { cols.push_back(static_cast<int>(i)); headers.push_back(t.columns[i].name); }
        } else {
            for (auto& name : st.columns) {
                int idx = t.column_index(name);
                if (idx < 0) throw std::runtime_error("Unknown column in SELECT: " + name);
                cols.push_back(idx);
                headers.push_back(name);
            }
        }
        QueryResult out; out.headers = headers;
        for (const auto& r : t.rows) {
            if (!st.where.has_value() || eval_condition(t, r, st.where.value())) {
                std::vector<std::string> row;
                row.reserve(cols.size());
                for (int idx : cols) row.push_back(cell_to_string(r[static_cast<size_t>(idx)]));
                out.rows.push_back(std::move(row));
            }
        }
        return out;
    }

    if (std::holds_alternative<StmtSelectJoin>(s)) {
        const auto& st = std::get<StmtSelectJoin>(s);
        const Table& t1 = db.get_table(st.left_table);
        const Table& t2 = db.get_table(st.right_table);
        int lidx = t1.column_index(st.left_col);
        int ridx = t2.column_index(st.right_col);
        if (lidx < 0) throw std::runtime_error("Unknown column in JOIN left: " + st.left_col);
        if (ridx < 0) throw std::runtime_error("Unknown column in JOIN right: " + st.right_col);
        // Prepare projection: if columns empty, project all from t1 then t2, else parse list possibly qualified
        struct Proj { int table; int idx; std::string header; };
        std::vector<Proj> proj;
        if (st.columns.empty()) {
            for (size_t i=0;i<t1.columns.size();++i) proj.push_back({1, (int)i, t1.columns[i].name});
            for (size_t i=0;i<t2.columns.size();++i) proj.push_back({2, (int)i, t2.columns[i].name});
        } else {
            for (auto c : st.columns) {
                c = trim(c);
                auto dot = c.find('.');
                if (dot == std::string::npos) {
                    // find in t1, else t2
                    int i1 = t1.column_index(c);
                    if (i1 >= 0) { proj.push_back({1, i1, c}); continue; }
                    int i2 = t2.column_index(c);
                    if (i2 >= 0) { proj.push_back({2, i2, c}); continue; }
                    throw std::runtime_error("Unknown column in SELECT: " + c);
                } else {
                    std::string tname = c.substr(0, dot);
                    std::string cname = c.substr(dot+1);
                    if (tname == st.left_table) {
                        int i = t1.column_index(cname);
                        if (i<0) throw std::runtime_error("Unknown column: "+c);
                        proj.push_back({1, i, c});
                    } else if (tname == st.right_table) {
                        int i = t2.column_index(cname);
                        if (i<0) throw std::runtime_error("Unknown column: "+c);
                        proj.push_back({2, i, c});
                    } else {
                        throw std::runtime_error("Unknown table qualifier: "+tname);
                    }
                }
            }
        }
        QueryResult out; out.headers.reserve(proj.size());
        for (auto& p : proj) out.headers.push_back(p.header);
        // naive nested loop join on equality
        for (const auto& r1 : t1.rows) {
            const Cell& lc = r1[(size_t)lidx];
            for (const auto& r2 : t2.rows) {
                const Cell& rc = r2[(size_t)ridx];
                bool eq = false;
                if (lc.index() == rc.index()) {
                    if (std::holds_alternative<long long>(lc)) eq = (std::get<long long>(lc) == std::get<long long>(rc));
                    else eq = (std::get<std::string>(lc) == std::get<std::string>(rc));
                }
                if (!eq) continue;
                std::vector<std::string> row;
                row.reserve(proj.size());
                for (auto& p : proj) {
                    const Cell& c = (p.table==1? r1[(size_t)p.idx] : r2[(size_t)p.idx]);
                    row.push_back(cell_to_string(c));
                }
                out.rows.push_back(std::move(row));
            }
        }
        return out;
    }

    throw std::runtime_error("Unknown statement variant");
}

} // namespace zydb
