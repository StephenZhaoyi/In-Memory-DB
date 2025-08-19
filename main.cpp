// Simple CLI that reads SQL statements from stdin and executes them.
#include "src/parser.hpp"
#include "src/executor.hpp"
#include "src/formatter.hpp"
#include "src/util.hpp"
#include "src/persist.hpp"
#ifdef USE_EDITLINE
#  if __has_include(<readline/readline.h>)
#    include <readline/readline.h>
#    include <readline/history.h>
#  elif __has_include(<editline/readline.h>)
#    include <editline/readline.h>
#  else
#    error "USE_EDITLINE defined but no readline headers found"
#  endif
#endif
#if defined(__unix__) || defined(__APPLE__)
#  include <unistd.h> // isatty
#  include <sys/ioctl.h> // TIOCGWINSZ
#endif
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <unordered_map>
#include <vector>
#include <fstream>

namespace {
struct Colors {
	const char* reset = "\033[0m";
	const char* bold = "\033[1m";
	const char* dim = "\033[2m";
	const char* red = "\033[31m";
	const char* green = "\033[32m";
	const char* yellow = "\033[33m";
	const char* blue = "\033[34m";
	const char* magenta = "\033[35m";
	const char* cyan = "\033[36m";
};

enum class ColorMode { Auto, Always, Never };
}

using namespace zydb;

int main(int argc, char** argv) {
	std::ios::sync_with_stdio(false);
	std::cin.tie(nullptr);

	bool use_csv = false;
	ColorMode colorMode = ColorMode::Auto;
	bool force_banner = false;
	bool suppress_banner = false;
	for (int i = 1; i < argc; ++i) {
		std::string a = argv[i];
		if (a == "--csv") use_csv = true;
		else if (a == "-h" || a == "--help") {
			std::cout << "In-Memory DB CLI\n"
			          << "Usage: zy_database [--csv] [--color=auto|always|never] [--help]\n\n"
			          << "- Reads SQL from stdin or interactively.\n"
			          << "- End SQL statements with ';'.\n"
			          << "- Interactive commands: .help, .exit\n"
			          << "- Extras: --banner (force show banner), --no-banner (suppress)\n";
			return 0;
		}
		else if (a.rfind("--color=", 0) == 0) {
			std::string v = a.substr(8);
			if (v == "always") colorMode = ColorMode::Always;
			else if (v == "never") colorMode = ColorMode::Never;
			else colorMode = ColorMode::Auto; // auto
		}
		else if (a == "--banner") { force_banner = true; }
		else if (a == "--no-banner") { suppress_banner = true; }
	}

	// Multi-database context
	struct Ctx {
		std::unordered_map<std::string, Database> dbs;
		std::string current_db;
		std::string current_table; // optional UI context
	} ctx;
	ctx.current_db = "default";
	ctx.current_table = "";
	ctx.dbs.emplace(ctx.current_db, Database{});
	auto cur_db = [&]() -> Database& { return ctx.dbs[ctx.current_db]; };
	std::string buffer;
	std::string line;
	bool in_quotes = false;

#if defined(__unix__) || defined(__APPLE__)
	bool stdin_tty = isatty(0);
	bool stdout_tty = isatty(1);
#else
	bool stdin_tty = false;
	bool stdout_tty = false;
#endif
	// In interactive mode, make cout unbuffered to ensure immediate display with readline
	if (stdin_tty) {
		std::cout.setf(std::ios::unitbuf);
	}
	bool enable_color = false;
	if (colorMode == ColorMode::Always) enable_color = true;
	else if (colorMode == ColorMode::Never) enable_color = false;
	else {
		const char* no_color = std::getenv("NO_COLOR");
		enable_color = stdout_tty && (no_color == nullptr);
	}
	Colors C;
	auto colorize = [&](const char* code) -> const char* { return enable_color ? code : ""; };

	// Helpers for a nicer, adaptive banner
	auto term_width = [&]() -> int {
#if defined(__unix__) || defined(__APPLE__)
		// Prefer env COLUMNS if set (useful when piped into tools that set it)
		if (const char* cols = std::getenv("COLUMNS")) {
			try { int v = std::stoi(cols); if (v > 20 && v < 1000) return v; } catch (...) {}
		}
		if (stdout_tty || isatty(2)) {
			struct winsize ws{};
			if (ioctl(2, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return ws.ws_col;
			if (ioctl(1, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0) return ws.ws_col;
		}
#endif
		return 80; // sensible default
	};

	auto center = [&](const std::string& s, int width) {
		if ((int)s.size() >= width) return s; // no padding if too long
		int pad = (width - (int)s.size()) / 2;
		return std::string(pad, ' ') + s;
	};

	// Load ASCII art from file with simple fallbacks
	auto read_art_file = [](const std::string& path) -> std::vector<std::string> {
		std::vector<std::string> lines;
		std::ifstream in(path);
		if (!in.good()) return lines;
		std::string s;
		while (std::getline(in, s)) {
			// strip trailing carriage returns for CRLF safety
			if (!s.empty() && s.back() == '\r') s.pop_back();
			lines.push_back(std::move(s));
		}
		return lines;
	};

	auto load_art_lines = [&]() -> std::vector<std::string> {
		// Env override takes precedence
		if (const char* env = std::getenv("ZYDB_ART")) {
			auto v = read_art_file(env);
			if (!v.empty()) return v;
		}
		// Try local directory, then parent (common when running from build/)
		for (const std::string& p : { std::string("ascii-text-art.txt"), std::string("../ascii-text-art.txt") }) {
			auto v = read_art_file(p);
			if (!v.empty()) return v;
		}
		// No fallback: if not found, return empty and skip art
		return {};
	};

	// Fancy banner in interactive mode, or forced by --banner
	bool show_banner = (!use_csv) && !suppress_banner && (force_banner || (stdin_tty && stdout_tty));
	if (show_banner) {
		const int W = std::max(60, term_width());
		// Simple gradient across lines
		const char* grad[5] = { C.magenta, C.blue, C.cyan, C.green, C.yellow };
		// Load external ASCII art if available
		std::vector<std::string> art = load_art_lines();
		// Feature lines
		std::string f1 = "ZYDB — In-Memory DB CLI";
		std::string f2 = "CREATE | INSERT | UPDATE | DELETE | SELECT | JOIN";
		std::string f3 = "Persistence: .save/.load";

		// Print to stderr to avoid stdout buffering and readline prompt interference
		auto hr = std::string(W, '=');
		std::cerr << colorize(C.dim) << hr << "\n" << colorize(C.reset);
		for (size_t i = 0; i < art.size(); ++i) {
			std::string line = center(art[i], W);
			std::cerr << (enable_color ? grad[std::min<size_t>(i,4)] : "") << line << colorize(C.reset) << "\n";
		}
		std::cerr << colorize(C.bold) << center(f1, W) << colorize(C.reset) << "\n";
		std::cerr << colorize(C.cyan) << center(f2, W) << colorize(C.reset) << "\n";
		std::cerr << colorize(C.green) << center(f3, W) << colorize(C.reset) << "\n";
		std::cerr << colorize(C.dim) << hr << colorize(C.reset) << "\n";
		std::cerr << colorize(C.dim) << center("Type SQL and end with ';'.  .help for help, Ctrl+D to exit.", W) << colorize(C.reset) << "\n" << std::flush;
	}

	auto print_help = [&](std::ostream& os){
		os << "Meta commands:\n"
		   << "  .help               Show this help\n"
		   << "  .exit               Exit the program\n"
		   << "  .dbs                List databases (current marked with *)\n"
		   << "  .use <db>           Switch/create database and make it current\n"
		   << "  .createdb <db>      Create a new empty database\n"
		   << "  .dropdb <db>        Drop a database (cannot drop current)\n"
		   << "  .tables             List tables in current database\n"
		   << "  .schema [tbl]       Show CREATE TABLE for all or a table (current DB)\n"
		   << "  .describe tbl       Show columns and types (current DB)\n"
		   << "  .table <tbl>        Set current table context (for prompt only)\n"
		   << "  .mode table|csv     Switch output format for SELECT\n"
		   << "  .read <sqlfile>     Execute SQL statements from a file\n"
		   << "  .save <file>        Save current database to file (persistence)\n"
		   << "  .load <file>        Load file into current database (replaces current)\n\n"
		   << "SQL supported (end with ';'):\n"
		   << "  CREATE TABLE name (col type, ...);      -- types: int, str\n"
		   << "  INSERT INTO name (cols..) VALUES (..),(...);\n"
		   << "  UPDATE name SET col=val [,..] [WHERE col op val];\n"
		   << "  DELETE FROM name [WHERE col op val];\n"
		   << "  SELECT [cols|*] FROM name [WHERE col op val];\n"
		   << "  SELECT cols FROM t1 INNER JOIN t2 ON t1.c = t2.d;   -- JOIN\n"
		   << "  ops: = != < <= > >=    strings use \"quotes\"\n\n"
		   << "Examples:\n"
		   << "  CREATE TABLE t (a int, b str);\n"
		   << "  INSERT INTO t (a,b) VALUES (1, \"x\"), (2, \"y\");\n"
		   << "  SELECT b,a FROM t WHERE a >= 2;\n"
		   << "  SELECT t1.name, t2.val FROM t1 INNER JOIN t2 ON t1.id = t2.owner;\n"
		   << "  .save mydb.txt\n"
		   << "  .load mydb.txt\n"
		   << "  .read examples/demo.sql\n\n"
		   << "Tips:\n"
		   << "  • Prompt shows current [db] and [tbl]. Use .use/.table to switch.\n"
		   << "  • End every SQL with ';'. Use .mode to switch CSV/table output.\n"
		   << "  • Use .schema and .describe to inspect table definitions.\n"
		   << "  • Use .save/.load to persist and restore the in-memory DB.\n"
		   << "  • JOIN lets you combine tables by matching columns.\n\n"
		   << "CLI options:\n"
		   << "  --csv                Output SELECT as CSV\n"
		   << "  --color=auto|always|never\n";
		os.flush();
	};

	bool running = true;

	auto process_ready = [&](std::string stmt) {
		stmt = trim(stmt);
		if (stmt.empty()) return;
		// support 'help;' as well
	if (stmt == "help" || stmt == ".help" || stmt == "\\help") { print_help(std::cout); return; }
		if (stmt == ".exit" || stmt == ".quit") { running = false; return; }
		try {
			auto t0 = std::chrono::steady_clock::now();
			auto ast = parse_statement(stmt);
			auto res = execute(cur_db(), ast);
			if (res.has_value()) {
				if (use_csv) std::cout << to_csv(res.value());
				else std::cout << to_ascii_table(res.value());
				std::cout.flush();
			}
			auto t1 = std::chrono::steady_clock::now();
			double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
			if (!use_csv && stdout_tty) {
				std::cerr << colorize(C.dim) << "[" << colorize(C.green) << "OK" << colorize(C.dim) << " " << (ms < 1.0 ? 1.0 : ms) << " ms]" << colorize(C.reset) << "\n";
			}
		} catch (const std::exception& e) {
			std::cerr << (enable_color ? std::string(C.red) + std::string(C.bold) + "Error: " + C.reset : std::string("Error: ")) << e.what() << "\n";
		}
	};

	auto feed_line = [&](const std::string& l){
		std::string t = trim(l);
		if (!t.empty() && (t[0] == '.' || t[0] == '\\' || t == "help")) {
			auto cmd = t;
			// split command and arg
			std::string arg;
			auto sp = cmd.find(' ');
			if (sp != std::string::npos) { arg = trim(cmd.substr(sp + 1)); cmd = cmd.substr(0, sp); }
			if (cmd == ".help" || cmd == "\\help" || cmd == "help") { print_help(std::cout); return; }
			if (cmd == ".exit" || cmd == ".quit") { running = false; return; }
			if (cmd == ".dbs") {
				if (ctx.dbs.empty()) { std::cout << "(no databases)\n"; std::cout.flush(); return; }
				for (auto& kv : ctx.dbs) {
					bool is_cur = (kv.first == ctx.current_db);
					std::cout << (is_cur ? "* " : "  ") << kv.first << "\n";
				}
				std::cout.flush();
				return;
			}
			if (cmd == ".use") {
				if (arg.empty()) { std::cerr << "Usage: .use <db>\n"; return; }
				if (!ctx.dbs.count(arg)) ctx.dbs.emplace(arg, Database{});
				ctx.current_db = arg;
				ctx.current_table.clear();
				std::cerr << colorize(C.dim) << "[db: " << ctx.current_db << "]" << colorize(C.reset) << "\n";
				return;
			}
			if (cmd == ".createdb") {
				if (arg.empty()) { std::cerr << "Usage: .createdb <db>\n"; return; }
				if (ctx.dbs.count(arg)) { std::cerr << "Database exists: " << arg << "\n"; return; }
				ctx.dbs.emplace(arg, Database{});
				std::cerr << colorize(C.dim) << "[created db: " << arg << "]" << colorize(C.reset) << "\n";
				return;
			}
			if (cmd == ".dropdb") {
				if (arg.empty()) { std::cerr << "Usage: .dropdb <db>\n"; return; }
				if (arg == ctx.current_db) { std::cerr << "Cannot drop current database. Use .use to switch first.\n"; return; }
				auto it = ctx.dbs.find(arg);
				if (it == ctx.dbs.end()) { std::cerr << "No such database: " << arg << "\n"; return; }
				ctx.dbs.erase(it);
				std::cerr << colorize(C.dim) << "[dropped db: " << arg << "]" << colorize(C.reset) << "\n";
				return;
			}
			if (cmd == ".tables") {
				if (cur_db().tables.empty()) { std::cout << "(no tables)\n"; std::cout.flush(); return; }
				for (auto& kv : cur_db().tables) { std::cout << kv.first << "\n"; }
				std::cout.flush();
				return;
			}
			if (cmd == ".schema") {
				auto emit = [&](const Table& tab){
					std::cout << "CREATE TABLE " << tab.name << " (";
					for (size_t i = 0; i < tab.columns.size(); ++i) {
						const auto& c = tab.columns[i];
						std::cout << c.name << ' ' << (c.type == ColType::Int ? "int" : "str");
						if (i + 1 < tab.columns.size()) std::cout << ", ";
					}
					std::cout << ");\n";
				};
				if (!arg.empty()) {
					try { emit(cur_db().get_table(arg)); } catch (const std::exception& e) { std::cerr << e.what() << "\n"; }
				} else {
					if (cur_db().tables.empty()) { std::cout << "-- no tables\n"; }
					for (auto& kv : cur_db().tables) emit(kv.second);
				}
				std::cout.flush();
				return;
			}
			if (cmd == ".describe" || cmd == ".cols") {
				if (arg.empty()) { std::cerr << "Usage: .describe <table>\n"; return; }
				try {
					const auto& tab = cur_db().get_table(arg);
					// Simple ASCII table for columns
					size_t w1 = 4; // Name
					size_t w2 = 4; // Type
					for (auto& c : tab.columns) {
						if (c.name.size() > w1) w1 = c.name.size();
						w2 = std::max(w2, (size_t)(c.type == ColType::Int ? 3 : 3)); // "int" or "str"
					}
					auto line = [&](char l, char m, char r){
						std::cout << l << std::string(w1 + 2, '-') << m << std::string(w2 + 2, '-') << r << "\n";
					};
					line('+','+','+');
					std::cout << "| " << std::left << std::setw(w1) << "name" << " | " << std::left << std::setw(w2) << "type" << " |\n";
					line('+','+','+');
					for (auto& c : tab.columns) {
						std::cout << "| " << std::left << std::setw(w1) << c.name << " | " << std::left << std::setw(w2) << (c.type == ColType::Int ? "int" : "str") << " |\n";
					}
					line('+','+','+');
					std::cout.flush();
				} catch (const std::exception& e) {
					std::cerr << e.what() << "\n";
				}
				return;
			}
			if (cmd == ".table") {
				if (arg.empty()) { ctx.current_table.clear(); std::cerr << colorize(C.dim) << "[tbl cleared]" << colorize(C.reset) << "\n"; return; }
				if (!cur_db().tables.count(arg)) { std::cerr << "No such table in current DB: " << arg << "\n"; return; }
				ctx.current_table = arg;
				std::cerr << colorize(C.dim) << "[tbl: " << ctx.current_table << "]" << colorize(C.reset) << "\n";
				return;
			}
			if (cmd == ".mode") {
				if (arg == "csv") { use_csv = true; std::cerr << colorize(C.dim) << "[mode: csv]" << colorize(C.reset) << "\n"; }
				else if (arg == "table" || arg == "ascii") { use_csv = false; std::cerr << colorize(C.dim) << "[mode: table]" << colorize(C.reset) << "\n"; }
				else { std::cerr << "Usage: .mode table|csv\n"; }
				return;
			}
			if (cmd == ".read" || cmd == ".source" || cmd == ".run") {
				if (arg.empty()) { std::cerr << "Usage: .read <sqlfile>\n"; return; }
				std::ifstream in(arg);
				if (!in.good()) { std::cerr << "Cannot open file: " << arg << "\n"; return; }
				// Ensure current database exists; if not, create and inform
				bool created_db = false;
				if (!ctx.dbs.count(ctx.current_db)) {
					ctx.dbs.emplace(ctx.current_db, Database{});
					created_db = true;
				}
				if (created_db) {
					std::cerr << colorize(C.dim) << "[created db: " << ctx.current_db << "]" << colorize(C.reset) << "\n";
				}
				std::cerr << colorize(C.dim) << "[reading into db: " << ctx.current_db << "]" << colorize(C.reset) << "\n";
				std::ostringstream ss; ss << in.rdbuf();
				std::string content = ss.str();
				try {
					auto stmts = split_statements(content);
					for (auto& s : stmts) process_ready(s);
					std::cerr << colorize(C.dim) << "[read " << stmts.size() << " statements into db: " << ctx.current_db << "]" << colorize(C.reset) << "\n";
				} catch (const std::exception& e) {
					std::cerr << e.what() << "\n";
				}
				return;
			}
			if (cmd == ".save") {
				if (arg.empty()) { std::cerr << "Usage: .save <file>\n"; return; }
				try { save_db(cur_db(), arg); std::cerr << colorize(C.dim) << "[saved]" << colorize(C.reset) << "\n"; }
				catch (const std::exception& e) { std::cerr << e.what() << "\n"; }
				return;
			}
			if (cmd == ".load") {
				if (arg.empty()) { std::cerr << "Usage: .load <file>\n"; return; }
				try { load_db(cur_db(), arg); std::cerr << colorize(C.dim) << "[loaded]" << colorize(C.reset) << "\n"; }
				catch (const std::exception& e) { std::cerr << e.what() << "\n"; }
				return;
			}
			std::cerr << (enable_color ? std::string(C.yellow) : std::string()) << "Unknown command: " << t << (enable_color ? std::string(C.reset) : std::string()) << "\n";
			return;
		}
		buffer.append(l);
		buffer.push_back('\n');
		size_t i = 0;
		while (i < buffer.size()) {
			char c = buffer[i];
			if (c == '"') { in_quotes = !in_quotes; }
			if (!in_quotes && c == ';') {
				std::string stmt = buffer.substr(0, i);
				process_ready(stmt);
				buffer.erase(0, i + 1);
				i = 0;
				continue;
			}
			++i;
		}
	};


#ifdef USE_EDITLINE
	{
	// Try libedit/readline interactive loop
		if (stdin_tty) {
			while (running) {
				std::string prompt;
				bool cont = (in_quotes || !trim(buffer).empty());
				if (enable_color) {
					if (cont) {
						prompt = std::string("\001") + C.yellow + "\002" + "...> " + "\001" + C.reset + "\002";
					} else {
						std::string ctxs = "[" + ctx.current_db + "]" + (ctx.current_table.empty()?"":"["+ctx.current_table+"] ");
						prompt = std::string("\001") + C.cyan + "\002" + ctxs + "zydb> " + "\001" + C.reset + "\002";
					}
				} else {
					if (cont) prompt = "...> ";
					else {
						std::string ctxs = "[" + ctx.current_db + "]" + (ctx.current_table.empty()?"":"["+ctx.current_table+"] ");
						prompt = ctxs + "zydb> ";
					}
				}
				char* ln = readline(prompt.c_str());
				if (!ln) break; // EOF
				std::string l(ln);
				if (!l.empty()) add_history(l.c_str());
				feed_line(l);
				free(ln);
			}
		} else {
			while (running && std::getline(std::cin, line)) feed_line(line);
		}
	}
#else
	if (stdin_tty && !use_csv) {
		while (running) {
			std::string prompt;
			if (in_quotes || !trim(buffer).empty()) prompt = (enable_color ? std::string(C.yellow) + "...> " + C.reset : std::string("...> "));
			else {
				std::string ctxs = "[" + ctx.current_db + "]" + (ctx.current_table.empty()?"":"["+ctx.current_table+"] ");
				prompt = (enable_color ? std::string(C.cyan) + ctxs + "zydb> " + C.reset : ctxs + "zydb> ");
			}
			std::cout << prompt << std::flush;
			if (!std::getline(std::cin, line)) break;
			feed_line(line);
		}
	} else {
		while (running && std::getline(std::cin, line)) feed_line(line);
	}
#endif
	// If any remaining non-whitespace after EOF, report missing semicolon
	if (!trim(buffer).empty()) {
		std::cerr << "Error: Missing semicolon at end of input\n";
		return 1;
	}
	return 0;
}
