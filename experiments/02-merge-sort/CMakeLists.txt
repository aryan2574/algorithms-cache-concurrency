add_executable(merge_sort main.cpp)

# Correctness tests of all three schedules. tests.cpp includes main.cpp (with `main` renamed),
# so main.cpp is not listed as a second source (CMake's header scanning rebuilds on changes).
add_executable(merge_sort_tests tests.cpp)
enable_testing()
add_test(NAME merge_sort_correctness COMMAND merge_sort_tests)
