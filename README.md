# In-memory database (C++20)

This CLI reads simplified SQL from stdin, executes it against an in-memory database, and prints results of SELECT queries.

Build (requires CMake ≥ 3.15 and a C++20 compiler like GCC 10+/Clang 10+):

1. Configure and build
	 - Linux/macOS:
		 - cmake -S . -B build
		 - cmake --build build -j

Run:

- Pipe a file with statements terminated by semicolons:
	- ./build/zy_database < examples/demo.sql

- Or type queries interactively and end input with Ctrl+D:
	- ./build/zy_database

Output formats:

- Default is ASCII table. Use --csv for CSV:
	- ./build/zy_database --csv < examples/demo.sql

Supported syntax (case-sensitive):

- CREATE TABLE name (col type, ...);  types: int, str
- INSERT INTO name (col, ...) VALUES ("str", 1), ("other", 2);
- DELETE FROM name;  or with WHERE col [=|!=|<|<=|>|>=] value;
- UPDATE name SET col = value[, ...] [WHERE ...];
- SELECT *|col[, ...] FROM name [WHERE ...];

Notes:

- Strings are double-quoted. No escape sequences required.
- Missing columns in INSERT are initialized to default: 0 for int, "" for str.