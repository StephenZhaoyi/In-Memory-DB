#include "persist.hpp"
#include "util.hpp"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace zydb {

static std::string escape_cell(const Cell& c) {
    if (std::holds_alternative<long long>(c)) return std::to_string(std::get<long long>(c));
    const auto& s = std::get<std::string>(c);
    return std::string("\"") + s + "\""; // project says no escaping needed
}

static Cell parse_cell(ColType t, const std::string& tok) {
    if (t == ColType::Int) {
        if (!is_integer(tok)) throw std::runtime_error("Invalid int in dump: " + tok);
        return Cell{to_integer(tok)};
    } else {
        if (tok.size() >= 2 && tok.front()=='"' && tok.back()=='"') return Cell{unquote(tok)};
        // allow bare empty string
        if (tok.empty()) return Cell{std::string("")};
        throw std::runtime_error("Invalid str in dump: " + tok);
    }
}

void save_db(const Database& db, const std::string& path) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open file for writing: " + path);
    out << "ZYDB1\n";
    for (const auto& kv : db.tables) {
        const Table& t = kv.second;
        out << "TABLE " << t.name << ' ' << t.columns.size() << ' ' << t.rows.size() << "\n";
        for (const auto& c : t.columns) {
            out << c.name << ' ' << (c.type==ColType::Int?"int":"str") << "\n";
        }
        for (const auto& r : t.rows) {
            for (size_t i = 0; i < r.size(); ++i) {
                if (i) out << '\t';
                out << escape_cell(r[i]);
            }
            out << "\n";
        }
    }
}

void load_db(Database& db, const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open file for reading: " + path);
    std::string line;
    if (!std::getline(in, line)) throw std::runtime_error("Empty dump file");
    if (line != "ZYDB1") throw std::runtime_error("Unsupported dump format");
    db.tables.clear();
    while (std::getline(in, line)) {
        if (line.rfind("TABLE ", 0) != 0) throw std::runtime_error("Expected TABLE header");
        std::istringstream ss(line.substr(6));
        std::string name; size_t ncol=0, nrow=0;
        ss >> name >> ncol >> nrow;
        if (!ss) throw std::runtime_error("Invalid TABLE header");
        Table t; t.name = name;
        for (size_t i=0;i<ncol;++i) {
            if (!std::getline(in, line)) throw std::runtime_error("Unexpected EOF in columns");
            std::istringstream cs(line);
            std::string cname, ctype; cs >> cname >> ctype;
            if (!cs) throw std::runtime_error("Invalid column line");
            ColType ct = (ctype=="int"?ColType::Int:ctype=="str"?ColType::Str:ColType::Str);
            if (!(ctype=="int"||ctype=="str")) throw std::runtime_error("Unknown type in dump: "+ctype);
            t.columns.push_back({cname, ct});
        }
        for (size_t r=0;r<nrow;++r) {
            if (!std::getline(in, line)) throw std::runtime_error("Unexpected EOF in rows");
            std::vector<std::string> toks = split_outside_quotes(line, '\t');
            if (toks.size() != t.columns.size()) throw std::runtime_error("Row length mismatch in dump");
            std::vector<Cell> row; row.reserve(toks.size());
            for (size_t i=0;i<toks.size();++i) row.push_back(parse_cell(t.columns[i].type, toks[i]));
            t.rows.push_back(std::move(row));
        }
        db.tables.emplace(t.name, std::move(t));
    }
}

} // namespace zydb
