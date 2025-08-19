#include "../src/parser.hpp"
#include "../src/executor.hpp"
#include "../src/formatter.hpp"
#include "../src/persist.hpp"
#include <cassert>
#include <iostream>
#include <string>

using namespace zydb;

static void run(const std::string& sql, Database& db) {
    for (auto& s : split_statements(sql)) {
        auto ast = parse_statement(s);
        (void)execute(db, ast);
    }
}

static QueryResult query(const std::string& sql, Database& db) {
    auto ast = parse_statement(sql);
    auto r = execute(db, ast);
    assert(r.has_value());
    return r.value();
}

int main() {
    {
        Database db;
        run("CREATE TABLE t (a int, b str);", db);
        run("INSERT INTO t (a,b) VALUES (1, \"x\"), (2, \"y\"), (3, \"y\");", db);
        auto r = query("SELECT * FROM t;", db);
        assert(r.rows.size() == 3);
        // WHERE and projection
        auto r2 = query("SELECT b,a FROM t WHERE a >= 2;", db);
        assert(r2.rows.size() == 2);
        assert(r2.headers[0] == "b" && r2.headers[1] == "a");
    }

    {
        Database db;
        run("CREATE TABLE t (a int, b str);", db);
        run("INSERT INTO t (a,b) VALUES (1, \"x\"), (2, \"y\"), (3, \"z\");", db);
        run("UPDATE t SET b=\"w\" WHERE a = 2;", db);
        auto r = query("SELECT b FROM t WHERE a = 2;", db);
        assert(r.rows.size() == 1);
        assert(r.rows[0][0] == "w");
        run("DELETE FROM t WHERE a != 3;", db);
        auto r2 = query("SELECT a FROM t;", db);
        assert(r2.rows.size() == 1 && r2.rows[0][0] == "3");
    }

    // JOIN
    {
        Database db;
        run("CREATE TABLE t1 (id int, name str);", db);
        run("CREATE TABLE t2 (owner int, val str);", db);
        run("INSERT INTO t1 (id,name) VALUES (1, \"A\"), (2, \"B\");", db);
        run("INSERT INTO t2 (owner,val) VALUES (1, \"X\"), (1, \"Y\"), (3, \"Z\");", db);
        auto r = query("SELECT t1.name, t2.val FROM t1 INNER JOIN t2 ON t1.id = t2.owner;", db);
        assert(r.rows.size() == 2);
    }

    // Persistence
    {
        Database db1;
        run("CREATE TABLE t (a int, b str);", db1);
        run("INSERT INTO t (a,b) VALUES (10, \"k\"), (20, \"m\");", db1);
        const std::string path = "/tmp/zydb_test_dump.txt";
        save_db(db1, path);
        Database db2;
        load_db(db2, path);
        auto r = query("SELECT * FROM t;", db2);
        assert(r.rows.size() == 2);
        assert(r.rows[0][0] == "10" && r.rows[0][1] == "k");
    }

    std::cout << "All tests passed\n";
    return 0;
}
