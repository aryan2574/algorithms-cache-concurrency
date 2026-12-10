// Correctness tests for experiment 02 (recursive, iterative and interval mergesort).
// Run: ./merge_sort_tests   (exit status 0 = all passed)
//
// The sorts live in main.cpp together with the benchmark program. To test the real code (not a
// copy) this file includes main.cpp with its `main` renamed. Nothing in main.cpp is changed.
//
// What is tested
//   1. Every version gives exactly the result of std::sort (a permutation of the input, sorted)
//      for all power-of-two sizes 1 ... 2^15 and for several input patterns: random, already
//      sorted, reverse sorted, all equal, only 4 distinct values, sawtooth, organ pipe, extreme
//      values. (The benchmark itself only compares a version with `recursive`, which is
//      itself only checked to be sorted: not independent.)
//   2. The classic iterative version also sorts lengths that are not powers of two.
//   3. The schedule of `interval` (docs/02-merge-sort/interval-bounds.md): the intervals produced
//      by the trailing-ones rule are exactly the merges of the recursive algorithm, in the same
//      order, for every power of two up to 2^12. The rule is written here independently of
//      mergesort_interval (the loop is not callable without sorting), so this tests the rule of
//      the document; item 1 tests that the code built on the rule sorts correctly.

#define main merge_sort_program_main
#include "main.cpp"
#undef main

#include <cstdint>
#include <iostream>
#include <numeric>
#include <utility>

static int checks = 0;
static int failures = 0;

#define CHECK(condition, message)                                                       \
    do {                                                                                \
        ++checks;                                                                       \
        if (!(condition)) {                                                             \
            ++failures;                                                                 \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " << message << "\n"; \
        }                                                                               \
    } while (0)

static std::mt19937_64 rng(2026);

static Array make_input(const std::string& pattern, std::size_t n) {
    Array a(n);
    std::uniform_int_distribution<Element> any(std::numeric_limits<Element>::min(), std::numeric_limits<Element>::max());
    for (std::size_t i = 0; i < n; ++i) {
        if (pattern == "random") a[i] = any(rng);
        else if (pattern == "sorted") a[i] = static_cast<Element>(i);
        else if (pattern == "reverse") a[i] = static_cast<Element>(n - i);
        else if (pattern == "equal") a[i] = 7;
        else if (pattern == "few_distinct") a[i] = static_cast<Element>(rng() % 4) - 2;
        else if (pattern == "sawtooth") a[i] = static_cast<Element>(i % 13) - 6;
        else if (pattern == "organ_pipe") a[i] = static_cast<Element>(i < n / 2 ? i : n - i);
        else /* extremes */ a[i] = (i % 3 == 0) ? std::numeric_limits<Element>::min()
                                  : (i % 3 == 1) ? std::numeric_limits<Element>::max() : 0;
    }
    return a;
}

static void test_all_versions_match_std_sort() {
    const char* patterns[] = {"random", "sorted", "reverse", "equal", "few_distinct", "sawtooth", "organ_pipe", "extremes"};
    for (const char* pattern : patterns) {
        for (std::size_t n = 1; n <= (std::size_t{1} << 15); n *= 2) {
            const Array input = make_input(pattern, n);
            Array expected = input;
            std::sort(expected.begin(), expected.end());
            for (const char* version : {"recursive", "iterative", "interval"}) {
                Array data = input, scratch(n, -1);
                sort_with(version, data, scratch);
                CHECK(data == expected, version << " pattern=" << pattern << " n=" << n);
            }
        }
    }
}

static void test_repeated_use_of_the_same_buffers() {
    // The benchmark sorts many times with one scratch buffer whose old contents are stale.
    const std::size_t n = 4096;
    Array scratch(n, 12345);
    for (const char* version : {"recursive", "iterative", "interval"}) {
        for (int round = 0; round < 4; ++round) {
            const Array input = make_input("random", n);
            Array data = input, expected = input;
            std::sort(expected.begin(), expected.end());
            sort_with(version, data, scratch);
            CHECK(data == expected, version << " reusing a dirty scratch buffer, round " << round);
        }
    }
}

static void test_iterative_any_length() {
    for (std::size_t n = 1; n <= 300; ++n) {
        const Array input = make_input("random", n);
        Array data = input, expected = input, scratch(n);
        std::sort(expected.begin(), expected.end());
        mergesort_iterative(data, scratch);
        CHECK(data == expected, "iterative n=" << n);
    }
}

// The merges of top-down mergesort in the order they happen (post-order), as inclusive [a, b].
static void recursive_order(std::size_t lo, std::size_t hi, std::vector<std::pair<std::size_t, std::size_t>>& out) {
    if (hi - lo <= 1) return;
    const std::size_t mid = lo + (hi - lo) / 2;
    recursive_order(lo, mid, out);
    recursive_order(mid, hi, out);
    out.emplace_back(lo, hi - 1);
}

// The rule of docs/02-merge-sort/interval-bounds.md, section 4: for every odd b, one interval
// [b - 2^i + 1, b] for i = 1 .. (number of trailing 1 bits of b), smallest first. The trailing
// ones are counted by hand (shifting), not with std::countr_one as the code does.
static std::vector<std::pair<std::size_t, std::size_t>> trailing_ones_order(std::size_t n) {
    std::vector<std::pair<std::size_t, std::size_t>> out;
    for (std::size_t b = 1; b < n; b += 2) {
        std::size_t x = b, i = 1;
        while ((x & 1) == 1) {
            out.emplace_back(b - (std::size_t{1} << i) + 1, b);
            x >>= 1;
            ++i;
        }
    }
    return out;
}

static void test_interval_schedule_equals_recursive_order() {
    // The worked example of the document, n = 8.
    const std::vector<std::pair<std::size_t, std::size_t>> doc = {{0, 1}, {2, 3}, {0, 3}, {4, 5}, {6, 7}, {4, 7}, {0, 7}};
    CHECK(trailing_ones_order(8) == doc, "documented list for n = 8");
    for (std::size_t n = 2; n <= (std::size_t{1} << 12); n *= 2) {
        std::vector<std::pair<std::size_t, std::size_t>> recursive;
        recursive_order(0, n, recursive);
        CHECK(recursive.size() == n - 1, "a merge tree over " << n << " leaves has n-1 merges");
        CHECK(trailing_ones_order(n) == recursive, "trailing-ones order = recursive order, n=" << n);
        // std::countr_one (used by the code) counts the same number of trailing ones as the loop.
        for (std::size_t b = 1; b < n; b += 2) {
            std::size_t x = b, ones = 0;
            while (x & 1) { x >>= 1; ++ones; }
            CHECK(static_cast<std::size_t>(std::countr_one(b)) == ones, "countr_one(" << b << ")");
        }
    }
}

static void test_input_rejections() {
    CHECK(is_power_of_two(1) && is_power_of_two(1024) && !is_power_of_two(0) && !is_power_of_two(6), "is_power_of_two");
    CHECK(known_version("interval") && !known_version("bogus"), "known_version");
}

int main() {
    test_all_versions_match_std_sort();
    test_repeated_use_of_the_same_buffers();
    test_iterative_any_length();
    test_interval_schedule_equals_recursive_order();
    test_input_rejections();
    std::cout << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
