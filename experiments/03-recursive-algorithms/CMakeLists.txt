add_executable(recursive_algorithms main.cpp algorithms.hpp)
add_executable(recursive_tests tests.cpp algorithms.hpp)

# `ctest` (or `cmake --build build --target test`) runs the correctness tests.
enable_testing()
add_test(NAME recursive_algorithms_correctness COMMAND recursive_tests)
