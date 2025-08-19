# ZYDB — In-Memory Database (C++20)

A tiny SQL-like in-memory database with a friendly CLI. It executes a simplified subset of SQL and prints results in an ASCII table or CSV.

## Requirements

- CMake ≥ 3.15
- C++20 compiler (GCC 10+/Clang 10+/MSVC 2019+)
- Interactive line editing:
  - libedit development library
    - Ubuntu/Debian: `sudo apt install libedit-dev` (or `libreadline-dev`)
    - Fedora: `sudo dnf install libedit-devel` (or `readline-devel`)

## Build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Flags:

- `-DWITH_EDITLINE=ON|OFF` (default ON): enable arrow keys/history via libedit/readline
- `-DUSE_GTEST=ON|OFF` (default ON): fetch and build GoogleTest-based tests

## Run

Pipe a file of SQL statements (end each with `;`):

```bash
./build/zy_database < examples/demo.sql
```

Interactive mode (supports history/arrow keys when editline is enabled):

```bash
./build/zy_database --banner
```

Tips:

- End every SQL statement with `;`
- Meta-commands (no `;`): `.help`, `.exit`, `.tables`, `.schema [tbl]`, `.describe tbl`, `.mode table|csv`, `.save <file>`, `.load <file>`
- CLI options: `--csv`, `--color=auto|always|never`, `--banner`, `--no-banner`

## ASCII banner (external file)

The welcome banner can load ASCII art from a text file. Each line is printed as-is and centered.

Search order at startup:

1. `ZYDB_ART` environment variable (full path)
2. `ascii-text-art.txt` in current working directory
3. `../ascii-text-art.txt` (convenient when running from `build/`)

If no file is found, only the subtitle and feature lines are shown (no built-in art).

Example:

```bash
echo "(your ascii art)" > ascii-text-art.txt
./build/zy_database --banner
# or
ZYDB_ART=/absolute/path/art.txt ./build/zy_database --banner
```

## Supported SQL

- `CREATE TABLE name (col type, ...);`  types: `int`, `str`
- `INSERT INTO name (col, ...) VALUES ("str", 1), ("other", 2);`
- `DELETE FROM name [WHERE col op value];` where `op` is `= != < <= > >=`
- `UPDATE name SET col = value[, ...] [WHERE col op value];`
- `SELECT *|col[, ...] FROM name [WHERE col op value];`
- `SELECT cols FROM t1 INNER JOIN t2 ON t1.c = t2.d;` (basic equality INNER JOIN)

Notes:

- Strings are double-quoted; no escape sequences required for typical input
- Missing columns in INSERT default to: `0` for `int`, `""` for `str`

## Persistence

.save mydb.txt
.load mydb.txt
```
## Requirements

- CMake ≥ 3.15
- C++20 compiler (GCC 10+/Clang 10+/MSVC 2019+)
- Interactive line editing uses libedit

Ubuntu quick start:
```bash
sudo apt update
sudo apt install -y build-essential cmake libedit-dev
```

Format is a simple, versioned text representation (human-readable).
Flags:
- `-DWITH_EDITLINE=ON|OFF` (default ON): enable arrow keys/history via libedit
## Testing

Two test suites are provided and integrated with CTest:
Interactive mode (supports history/arrow keys when libedit is enabled):

1) Minimal assertions (no external deps): `zydb_tests`
Tips:
- Prompt shows current context: `[db][tbl]zydb>` (set by `.use` / `.table`)
- End every SQL statement with `;`
- Meta-commands (no `;`):
  - Databases: `.dbs`, `.use <db>`, `.createdb <db>`, `.dropdb <db>`
  - Tables: `.tables`, `.schema [tbl]`, `.describe tbl`, `.table <tbl>`
  - Modes & IO: `.mode table|csv`, `.read <sqlfile>`, `.save <file>`, `.load <file>`
- CLI options: `--csv`, `--color=auto|always|never`, `--banner`, `--no-banner`

2) GoogleTest suite (optional): `zydb_gtests`
Use meta-commands to save/load the entire in-memory DB (affects the current database only):
- Enabled by `-DUSE_GTEST=ON` (default ON, uses FetchContent to download googletest v1.14.0)
Format is a simple, versioned text representation (human-readable).
`.read <sqlfile>` executes statements into the current database; if the current database does not exist, it is created automatically and a note is printed.
- Run: `ctest --test-dir build --output-on-failure -R zydb_gtests`
- Or: `./build/zydb_gtests`

## Troubleshooting

- Arrow keys/history not working:

  - Ensure `WITH_EDITLINE=ON` and `libedit-dev` is installed。
  - Reconfigure: `cmake -S . -B build -DWITH_EDITLINE=ON`.

```bash
ctest --test-dir build --output-on-failure -j
```

## Troubleshooting

- Arrow keys/history not working:

  - Ensure `WITH_EDITLINE=ON` and a dev library is installed (`libedit-dev` or `libreadline-dev`).
  - Reconfigure: `cmake -S . -B build -DWITH_EDITLINE=ON`.
- Banner not showing:

  - Use `--banner` to force display.
  - Confirm your ASCII file path per the search order above.
- Semicolon required:

  - The parser expects each SQL statement to end with `;` in interactive and piped modes.

## Examples

```sql
CREATE TABLE users(id int, name str);
INSERT INTO users(id,name) VALUES (1, "Ann"), (2, "Bob");
SELECT * FROM users;

CREATE TABLE posts(id int, owner int, title str);
INSERT INTO posts(id,owner,title) VALUES (10,1,"Hi"),(11,2,"Yo");
SELECT users.name, posts.title FROM users INNER JOIN posts ON users.id = posts.owner;
```

Run examples from file:

```bash
./build/zy_database < examples/demo.sql
```
