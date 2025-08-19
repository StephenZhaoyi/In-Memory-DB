#include <gtest/gtest.h>
#include "parser.hpp"
#include "executor.hpp"
#include "database.hpp"
#include "formatter.hpp"

using namespace zydb;

TEST(DB, CreateInsertSelect) {
  Database db;
  execute(db, parse_statement("CREATE TABLE t(a int, b str)"));
  execute(db, parse_statement("INSERT INTO t(a,b) VALUES (1,\"x\"), (2,\"y\")"));
  auto res = execute(db, parse_statement("SELECT a,b FROM t"));
  ASSERT_TRUE(res.has_value());
  ASSERT_EQ(res->headers.size(), 2u);
  EXPECT_EQ(res->headers[0], "a");
  EXPECT_EQ(res->headers[1], "b");
  ASSERT_EQ(res->rows.size(), 2u);
}

TEST(DB, WhereAndUpdateDelete) {
  Database db;
  execute(db, parse_statement("CREATE TABLE t(a int, b str)"));
  execute(db, parse_statement("INSERT INTO t(a,b) VALUES (1,\"x\"), (2,\"y\"), (3,\"z\")"));
  auto res = execute(db, parse_statement("SELECT a FROM t WHERE a >= 2"));
  ASSERT_TRUE(res.has_value());
  ASSERT_EQ(res->rows.size(), 2u);
  execute(db, parse_statement("UPDATE t SET b=\"yy\" WHERE a = 2"));
  auto res2 = execute(db, parse_statement("SELECT b FROM t WHERE a = 2"));
  ASSERT_TRUE(res2.has_value());
  ASSERT_EQ(res2->rows.size(), 1u);
  EXPECT_EQ(res2->rows[0][0], "yy");
  execute(db, parse_statement("DELETE FROM t WHERE a = 1"));
  auto res3 = execute(db, parse_statement("SELECT a FROM t"));
  ASSERT_TRUE(res3.has_value());
  ASSERT_EQ(res3->rows.size(), 2u);
}

TEST(DB, JoinAndPersist) {
  Database db;
  execute(db, parse_statement("CREATE TABLE users(id int, name str)"));
  execute(db, parse_statement("CREATE TABLE posts(id int, owner int, title str)"));
  execute(db, parse_statement("INSERT INTO users(id,name) VALUES (1,\"Ann\"),(2,\"Bob\")"));
  execute(db, parse_statement("INSERT INTO posts(id,owner,title) VALUES (10,1,\"Hi\"),(11,2,\"Yo\")"));
  auto res = execute(db, parse_statement("SELECT users.name, posts.title FROM users INNER JOIN posts ON users.id = posts.owner"));
  ASSERT_TRUE(res.has_value());
  ASSERT_EQ(res->rows.size(), 2u);
}
