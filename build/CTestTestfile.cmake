# CMake generated Testfile for 
# Source directory: /home/zhaos/Projects/In-Memory-DB
# Build directory: /home/zhaos/Projects/In-Memory-DB/build
# 
# This file includes the relevant testing commands required for 
# testing this directory and lists subdirectories to be tested as well.
add_test(zydb_tests "/home/zhaos/Projects/In-Memory-DB/build/zydb_tests")
set_tests_properties(zydb_tests PROPERTIES  _BACKTRACE_TRIPLES "/home/zhaos/Projects/In-Memory-DB/CMakeLists.txt;44;add_test;/home/zhaos/Projects/In-Memory-DB/CMakeLists.txt;0;")
add_test(zydb_gtests "/home/zhaos/Projects/In-Memory-DB/build/zydb_gtests")
set_tests_properties(zydb_gtests PROPERTIES  _BACKTRACE_TRIPLES "/home/zhaos/Projects/In-Memory-DB/CMakeLists.txt;66;add_test;/home/zhaos/Projects/In-Memory-DB/CMakeLists.txt;0;")
subdirs("_deps/googletest-build")
