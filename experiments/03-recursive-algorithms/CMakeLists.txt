add_executable(recursive_algorithms main.cpp algorithms.hpp)
add_executable(recursive_tests tests.cpp algorithms.hpp reference.hpp)
# Result verification at large sizes (exact NTT reference, rounding error); not a benchmark.
add_executable(recursive_verify verify.cpp algorithms.hpp reference.hpp)

# `ctest --test-dir build` (or `cmake --build build --target test`) runs the correctness tests;
# the root CMakeLists.txt enables testing for the whole build.
enable_testing()
add_test(NAME recursive_algorithms_correctness COMMAND recursive_tests)
