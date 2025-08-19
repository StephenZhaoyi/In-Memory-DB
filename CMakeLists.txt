cmake_minimum_required(VERSION 3.15.0)

project(zy_Database CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(zy_database
	main.cpp
	src/database.cpp
	src/parser.cpp
	src/executor.cpp
	src/formatter.cpp
	src/persist.cpp
	src/util.cpp
)

target_include_directories(zy_database PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	target_compile_options(zy_database PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional: line-editing (arrow keys, history) in interactive mode via libedit/readline
option(WITH_EDITLINE "Enable libedit/readline for interactive input" ON)
if (WITH_EDITLINE)
	find_library(EDITLINE_LIB NAMES edit readline)
	if (EDITLINE_LIB)
		target_link_libraries(zy_database PRIVATE ${EDITLINE_LIB})
		target_compile_definitions(zy_database PRIVATE USE_EDITLINE)
	else()
		message(FATAL_ERROR "WITH_EDITLINE=ON but no libedit or readline library found")
	endif()
endif()

# Tests (Extension option 2)
enable_testing()
add_executable(zydb_tests tests/test_basic.cpp src/database.cpp src/parser.cpp src/executor.cpp src/formatter.cpp src/persist.cpp src/util.cpp)
target_include_directories(zydb_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
	target_compile_options(zydb_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_test(NAME zydb_tests COMMAND zydb_tests)

# Optional: GoogleTest integration (OFFLINE note: requires network to fetch)
option(USE_GTEST "Enable GoogleTest-based tests (FetchContent)" ON)
if (USE_GTEST)
	include(FetchContent)
	FetchContent_Declare(
		googletest
		URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
	)
	# On MSVC this avoids conflicting CRTs; harmless elsewhere
	set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
	FetchContent_MakeAvailable(googletest)

	add_executable(zydb_gtests
		tests/gtest_basic.cpp
		src/database.cpp src/parser.cpp src/executor.cpp src/formatter.cpp src/persist.cpp src/util.cpp)
	target_include_directories(zydb_gtests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
	if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
		target_compile_options(zydb_gtests PRIVATE -Wall -Wextra -Wpedantic)
	endif()
	target_link_libraries(zydb_gtests PRIVATE gtest_main)
	add_test(NAME zydb_gtests COMMAND zydb_gtests)
endif()