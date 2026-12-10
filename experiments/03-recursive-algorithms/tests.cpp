// Correctness tests for experiment 03. Every algorithm is checked against an independent,
// obviously-correct reference on many sizes (including odd and non-power-of-two sizes) and on
// special inputs. Run: ./recursive_tests   (exit status 0 = all passed)
//
// The second half of the file tests the verification tools of reference.hpp (the NTT product, the
// evaluation modulo 2^61 - 1, the long double reference rows and the error bounds), so that the
// large-size verification of verify.cpp rests on references that are themselves tested.

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "algorithms.hpp"
#include "reference.hpp"

using namespace rec;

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

static Matrix random_matrix(int n) {
    std::uniform_real_distribution<double> d(-1.0, 1.0);
    Matrix M(static_cast<std::size_t>(n) * n);
    for (double& x : M) x = d(rng);
    return M;
}

static Poly random_poly(int n) {
    std::uniform_int_distribution<int> d(-100, 100);
    Poly p(n);
    for (auto& x : p) x = d(rng);
    return p;
}

static double max_abs_diff(const Matrix& X, const Matrix& Y) {
    double m = 0.0;
    for (std::size_t i = 0; i < X.size(); ++i) m = std::max(m, std::abs(X[i] - Y[i]));
    return m;
}

// ----------------------------------------------------------------------------- polynomials

static void test_polynomial_worked_example() {
    // (3 + 4x + 6x^2 + 2x^3) * (2 + x) = 6 + 11x + 16x^2 + 10x^3 + 2x^4  (the example from the theory)
    const Poly a = {3, 4, 6, 2}, b = {2, 1};
    const Poly expected = {6, 11, 16, 10, 2};
    CHECK(poly_schoolbook(a, b) == expected, "schoolbook worked example");
    CHECK(poly_recursive(a, b, 1) == expected, "recursive worked example (cutoff 1)");
    CHECK(poly_karatsuba(a, b, 1) == expected, "karatsuba worked example (cutoff 1)");
    CHECK(poly_karatsuba(b, a, 1) == expected, "karatsuba is symmetric in its arguments");
}

static void test_polynomial_special_cases() {
    const Poly zero(5, 0), a = {3, 4, 6, 2}, one = {1};
    CHECK(poly_karatsuba(a, zero, 1) == Poly(8, 0), "a * 0 = 0 (karatsuba)");
    CHECK(poly_recursive(a, zero, 1) == Poly(8, 0), "a * 0 = 0 (recursive)");
    CHECK(poly_karatsuba(a, one, 1) == a, "a * 1 = a (karatsuba)");
    CHECK(poly_recursive(one, a, 1) == a, "1 * a = a (recursive)");
    CHECK(poly_karatsuba(one, one, 1) == Poly{1}, "1 * 1 = 1");
    const Poly x = {0, 1};  // multiplying by x shifts the coefficients
    CHECK(poly_karatsuba(a, x, 1) == (Poly{0, 3, 4, 6, 2}), "a * x shifts coefficients");
    // (1 + x)^2 = 1 + 2x + x^2; (1 + x)^3 = 1 + 3x + 3x^2 + x^3
    const Poly p = {1, 1};
    CHECK(poly_karatsuba(p, p, 1) == (Poly{1, 2, 1}), "(1+x)^2");
    CHECK(poly_karatsuba(poly_karatsuba(p, p, 1), p, 1) == (Poly{1, 3, 3, 1}), "(1+x)^3");
    // Two different lengths, and the longer first / second.
    const Poly c = random_poly(37), d = random_poly(5);
    CHECK(poly_karatsuba(c, d, 2) == poly_schoolbook(c, d), "different lengths 37 x 5");
    CHECK(poly_karatsuba(d, c, 2) == poly_schoolbook(d, c), "different lengths 5 x 37");
    CHECK(poly_recursive(c, d, 2) == poly_schoolbook(c, d), "recursive, different lengths 37 x 5");
}

static void test_polynomial_all_sizes() {
    // Exact integer arithmetic: results must be identical, not just close.
    for (int n = 1; n <= 130; ++n) {
        const Poly a = random_poly(n), b = random_poly(n);
        const Poly expected = poly_schoolbook(a, b);
        CHECK(expected.size() == static_cast<std::size_t>(2 * n - 1), "product has 2n-1 coefficients, n=" << n);
        for (int cutoff : {1, 2, 3, 8, 32}) {
            CHECK(poly_recursive(a, b, cutoff) == expected, "recursive n=" << n << " cutoff=" << cutoff);
            CHECK(poly_karatsuba(a, b, cutoff) == expected, "karatsuba n=" << n << " cutoff=" << cutoff);
        }
    }
}

static void test_polynomial_large_by_evaluation() {
    // Large sizes: compare with schoolbook once (n = 3000), and by evaluation at random points
    // modulo a prime for a bigger one (the identity (ab)(x) = a(x) b(x) mod p).
    const std::int64_t p = 1'000'000'007;
    for (int n : {3000, 65536}) {
        const Poly a = random_poly(n), b = random_poly(n);
        const Poly kara = poly_karatsuba(a, b, 32);
        const Poly rec = poly_recursive(a, b, 32);
        if (n <= 4096) {
            const Poly expected = poly_schoolbook(a, b);
            CHECK(kara == expected, "karatsuba n=" << n << " equals schoolbook");
            CHECK(rec == expected, "recursive n=" << n << " equals schoolbook");
        }
        for (int t = 0; t < 3; ++t) {
            const std::int64_t x = 2 + static_cast<std::int64_t>(rng() % 1'000'000);
            const std::int64_t want = poly_eval_mod(a, x, p) * poly_eval_mod(b, x, p) % p;
            CHECK(poly_eval_mod(kara, x, p) == want, "karatsuba evaluation n=" << n);
            CHECK(poly_eval_mod(rec, x, p) == want, "recursive evaluation n=" << n);
        }
    }
}

// ----------------------------------------------------------------------------- matrices

static void test_matrix_known_values() {
    // [[1,2],[3,4]] * [[5,6],[7,8]] = [[19,22],[43,50]]
    const Matrix A = {1, 2, 3, 4}, B = {5, 6, 7, 8};
    const Matrix expected = {19, 22, 43, 50};
    Matrix C(4);
    mm_naive(A, B, C, 2);
    CHECK(C == expected, "naive 2x2");
    mm_loops(A, B, C, 2);
    CHECK(C == expected, "loops 2x2");
    mm_recursive(A, B, C, 2, 1);
    CHECK(C == expected, "recursive 2x2 (cutoff 1)");
    multiply_strassen(A, B, C, 2, 1);
    CHECK(C == expected, "strassen 2x2 (cutoff 1)");  // integers: exact in double
}

static void test_matrix_special_cases() {
    for (int n : {1, 2, 3, 8, 17, 64}) {
        const Matrix A = random_matrix(n);
        Matrix I(static_cast<std::size_t>(n) * n, 0.0), Z(I.size(), 0.0), C(I.size());
        for (int i = 0; i < n; ++i) I[static_cast<std::size_t>(i) * n + i] = 1.0;
        multiply_strassen(A, I, C, n, 2);
        CHECK(max_abs_diff(C, A) < 1e-12, "strassen A * I = A, n=" << n);
        multiply_strassen(I, A, C, n, 2);
        CHECK(max_abs_diff(C, A) < 1e-12, "strassen I * A = A, n=" << n);
        mm_recursive(A, I, C, n, 2);
        CHECK(max_abs_diff(C, A) == 0.0, "recursive A * I = A exactly, n=" << n);
        multiply_strassen(A, Z, C, n, 2);
        CHECK(max_abs_diff(C, Z) == 0.0, "strassen A * 0 = 0, n=" << n);
        mm_recursive(Z, A, C, n, 2);
        CHECK(max_abs_diff(C, Z) == 0.0, "recursive 0 * A = 0, n=" << n);
    }
}

static void test_matrix_all_sizes() {
    // Strassen is allowed a small rounding difference; the 8-way recursion sums in the same
    // order as the loops and has to match them to the last bit.
    for (int n = 1; n <= 70; ++n) {
        const Matrix A = random_matrix(n), B = random_matrix(n);
        Matrix ref(A.size()), C(A.size());
        mm_naive(A, B, ref, n);
        mm_loops(A, B, C, n);
        CHECK(max_abs_diff(C, ref) < 1e-12, "loops vs naive n=" << n);
        for (int cutoff : {1, 2, 4, 16, 64}) {
            mm_recursive(A, B, C, n, cutoff);
            CHECK(max_abs_diff(C, ref) < 1e-12, "recursive n=" << n << " cutoff=" << cutoff);
            multiply_strassen(A, B, C, n, cutoff);
            CHECK(max_abs_diff(C, ref) < 1e-10, "strassen n=" << n << " cutoff=" << cutoff);
        }
    }
}

static void test_matrix_larger() {
    for (int n : {100, 128, 200, 256, 333}) {
        const Matrix A = random_matrix(n), B = random_matrix(n);
        Matrix ref(A.size()), C(A.size());
        mm_loops(A, B, ref, n);
        mm_recursive(A, B, C, n, 32);
        CHECK(max_abs_diff(C, ref) < 1e-11, "recursive n=" << n);
        multiply_strassen(A, B, C, n, 32);
        CHECK(max_abs_diff(C, ref) < 1e-9, "strassen n=" << n);
    }
}

static void test_matrix_algebra() {
    // Associativity: (A B) C = A (B C) up to rounding, computed with Strassen.
    const int n = 64;
    const Matrix A = random_matrix(n), B = random_matrix(n), C = random_matrix(n);
    Matrix AB(A.size()), BC(A.size()), left(A.size()), right(A.size());
    multiply_strassen(A, B, AB, n, 8);
    multiply_strassen(AB, C, left, n, 8);
    multiply_strassen(B, C, BC, n, 8);
    multiply_strassen(A, BC, right, n, 8);
    CHECK(max_abs_diff(left, right) < 1e-9, "strassen is associative up to rounding");
}

// ----------------------------------------------------------------------------- reference tools

static Poly random_poly_range(int n, std::int64_t B) {
    std::uniform_int_distribution<std::int64_t> d(-B, B);
    Poly p(n);
    for (auto& x : p) x = d(rng);
    return p;
}

static long long count_differences(const Poly& x, const Poly& y) {
    if (x.size() != y.size()) return -1;
    long long diff = 0;
    for (std::size_t i = 0; i < x.size(); ++i) diff += x[i] != y[i];
    return diff;
}

static void test_ntt_reference() {
    // The exact NTT product must equal schoolbook for every small size, both coefficient ranges
    // (coefficients up to 1e6 give products up to n * 1e12), and different lengths.
    for (int n = 1; n <= 70; ++n) {
        for (std::int64_t B : {std::int64_t{100}, std::int64_t{1'000'000}}) {
            const Poly a = random_poly_range(n, B), b = random_poly_range(n, B);
            CHECK(ntt_multiply_exact(a, b) == poly_schoolbook(a, b), "ntt n=" << n << " B=" << B);
        }
    }
    for (int n : {127, 128, 129, 1000, 4097}) {
        const Poly a = random_poly_range(n, 1'000'000), b = random_poly_range(n, 1'000'000);
        CHECK(ntt_multiply_exact(a, b) == poly_schoolbook(a, b), "ntt n=" << n << " large coefficients");
    }
    const Poly c = random_poly_range(37, 100), d = random_poly_range(5, 100);
    CHECK(ntt_multiply_exact(c, d) == poly_schoolbook(c, d), "ntt different lengths 37 x 5");
    CHECK(ntt_multiply_exact(d, c) == poly_schoolbook(d, c), "ntt different lengths 5 x 37");
    CHECK(ntt_multiply_exact({3, 4, 6, 2}, {2, 1}) == (Poly{6, 11, 16, 10, 2}), "ntt worked example");
    // The largest product the two-prime reference can represent is about 2.3e17: the extreme
    // values +-limit must survive the reconstruction with the right sign.
    const std::int64_t big = kNttExactLimit;
    CHECK(ntt_multiply_exact({big}, {1}) == Poly{big}, "ntt reconstructs +limit");
    CHECK(ntt_multiply_exact({-big}, {1}) == Poly{-big}, "ntt reconstructs -limit");
}

static void test_reference_detects_errors() {
    // A verification that cannot fail proves nothing: a single wrong coefficient must be found.
    const int n = 5000;
    const Poly a = random_poly(n), b = random_poly(n);
    const Poly good = poly_karatsuba(a, b, 32), reference = ntt_multiply_exact(a, b);
    CHECK(count_differences(good, reference) == 0, "karatsuba equals the NTT reference at n=" << n);
    for (std::size_t position : {std::size_t{0}, std::size_t{n - 1}, std::size_t{2 * n - 2}}) {
        Poly bad = good;
        bad[position] += 1;
        CHECK(count_differences(bad, reference) == 1, "one wrong coefficient is counted, position " << position);
        const std::uint64_t x = 2 + rng() % 1'000'000;
        CHECK(poly_eval_mod61(bad, x) != mul_mod61(poly_eval_mod61(a, x), poly_eval_mod61(b, x)),
              "evaluation modulo 2^61-1 detects the wrong coefficient at " << position);
    }
    Poly shorter = good;
    shorter.pop_back();
    CHECK(count_differences(shorter, reference) == -1, "a result of the wrong length is reported");
}

static void test_ntt_large_exact() {
    // Exactness at sizes where schoolbook is too slow to be the reference.
    {
        const int n = 1 << 17;
        const Poly a = random_poly(n), b = random_poly(n);
        const Poly reference = ntt_multiply_exact(a, b);
        CHECK(count_differences(poly_karatsuba(a, b, 32), reference) == 0, "karatsuba n=2^17 equals NTT");
        CHECK(count_differences(poly_karatsuba(a, b, 8), reference) == 0, "karatsuba n=2^17 cutoff 8 equals NTT");
    }
    {
        const int n = 1 << 15;
        const Poly a = random_poly(n), b = random_poly(n);
        const Poly reference = ntt_multiply_exact(a, b);
        CHECK(count_differences(poly_recursive(a, b, 32), reference) == 0, "4-way recursion n=2^15 equals NTT");
        CHECK(count_differences(poly_schoolbook(a, b), reference) == 0, "schoolbook n=2^15 equals NTT");
    }
    {
        // Non-power-of-two and unequal lengths.
        const Poly a = random_poly(100003), b = random_poly(70001);
        CHECK(count_differences(poly_karatsuba(a, b, 16), ntt_multiply_exact(a, b)) == 0,
              "karatsuba 100003 x 70001 equals NTT");
    }
}

static void test_higher_coefficients() {
    // Larger numbers: coefficients in [-1e6, 1e6]. Products reach n * 1e12; Karatsuba's
    // intermediates are larger still (karatsuba_overflow_bound) but must stay inside int64.
    CHECK(karatsuba_overflow_bound(1, 32, 10) == 400.0L, "overflow bound for n=1");
    CHECK(karatsuba_overflow_bound(64, 32, 10) == 4.0L * 64 * 100 * 2, "overflow bound, 1 level");
    CHECK(karatsuba_overflow_bound(65, 32, 10) == 4.0L * 65 * 100 * 4, "overflow bound, 2 levels (65 -> 33 -> 17)");
    CHECK(plain_overflow_bound(1000, 100) == 1e7L, "plain overflow bound");
    for (int n : {16, 100, 1000, 3000}) {
        const std::int64_t B = 1'000'000;
        for (int cutoff : {1, 8, 32}) {
            if (karatsuba_overflow_bound(n, cutoff, B) >= 9.2e18L) continue;
            const Poly a = random_poly_range(n, B), b = random_poly_range(n, B);
            const Poly expected = poly_schoolbook(a, b);
            CHECK(poly_karatsuba(a, b, cutoff) == expected, "karatsuba n=" << n << " B=1e6 cutoff=" << cutoff);
            CHECK(poly_recursive(a, b, cutoff) == expected, "recursive n=" << n << " B=1e6 cutoff=" << cutoff);
        }
    }
    // The bound must be conservative: it is never smaller than the real largest coefficient.
    const Poly a = random_poly_range(2000, 1'000'000), b = random_poly_range(2000, 1'000'000);
    std::int64_t largest = 0;
    for (std::int64_t c : poly_karatsuba(a, b, 8)) largest = std::max<std::int64_t>(largest, c < 0 ? -c : c);
    CHECK(static_cast<long double>(largest) <= karatsuba_overflow_bound(2000, 8, 1'000'000), "bound >= actual result");
}

static void test_mod61() {
    for (int t = 0; t < 1000; ++t) {
        const std::uint64_t a = rng() % kMersenne61, b = rng() % kMersenne61;
        const std::uint64_t want = static_cast<std::uint64_t>(static_cast<unsigned __int128>(a) * b % kMersenne61);
        CHECK(mul_mod61(a, b) == want, "mul_mod61 " << a << " * " << b);
    }
    CHECK(mul_mod61(kMersenne61 - 1, kMersenne61 - 1) == 1, "(-1) * (-1) = 1");
    CHECK(poly_eval_mod61({1, 2, 1}, 5) == 36, "(1 + x)^2 at x = 5");
    CHECK(poly_eval_mod61({-1}, 7) == kMersenne61 - 1, "negative coefficient is reduced to p - 1");
    CHECK(poly_eval_mod61({3, 4, 6, 2}, 1) == 15, "sum of the coefficients at x = 1");
    CHECK(poly_eval_mod61({3, 4, 6, 2}, kMersenne61 - 1) == 3, "3 - 4 + 6 - 2 = 3 at x = -1");
    // The identity the verification relies on: (ab)(x) = a(x) b(x).
    const Poly a = random_poly(500), b = random_poly(300);
    const Poly product = poly_schoolbook(a, b);
    for (int t = 0; t < 5; ++t) {
        const std::uint64_t x = 2 + rng() % (kMersenne61 - 4);
        CHECK(poly_eval_mod61(product, x) == mul_mod61(poly_eval_mod61(a, x), poly_eval_mod61(b, x)),
              "(ab)(x) = a(x) b(x) modulo 2^61-1");
    }
}

static void test_matrix_reference_tools() {
    const int n = 37;
    const Matrix A = random_matrix(n), B = random_matrix(n);
    Matrix ref(A.size());
    mm_naive(A, B, ref, n);
    std::vector<long double> row;
    for (int i : {0, 18, 36}) {
        matrix_row_reference(A, B, n, i, row);
        double worst = 0.0;
        for (int j = 0; j < n; ++j)
            worst = std::max(worst, std::abs(static_cast<double>(row[j]) - ref[static_cast<std::size_t>(i) * n + j]));
        CHECK(worst < 1e-13, "long double reference row " << i << " agrees with the loops");
    }
    const StrassenShape s1 = strassen_shape(64, 64), s2 = strassen_shape(1000, 64), s3 = strassen_shape(2048, 64),
                        s4 = strassen_shape(100, 64);
    CHECK(s1.padded == 64 && s1.base == 64 && s1.levels == 0, "shape 64, cutoff 64: no recursion");
    CHECK(s2.padded == 1008 && s2.base == 63 && s2.levels == 4, "shape 1000, cutoff 64: 63 * 2^4 = 1008");
    CHECK(s3.padded == 2048 && s3.base == 64 && s3.levels == 5, "shape 2048, cutoff 64: 64 * 2^5");
    CHECK(s4.padded == 100 && s4.base == 50 && s4.levels == 1, "shape 100, cutoff 64: 50 * 2");
    // Without recursion Strassen's bound is the plain bound (n^2 u); with recursion it is larger.
    CHECK(std::abs(strassen_error_bound(64, 64) / (64.0 * 64 * kUnitRoundoff) - 1.0) < 1e-12, "Strassen bound without levels = n^2 u");
    CHECK(std::abs(plain_error_bound(64) / (64.0 * 64 * kUnitRoundoff) - 1.0) < 1e-3, "plain bound is about n^2 u");
    CHECK(strassen_error_bound(1024, 64) > plain_error_bound(1024), "Strassen's bound exceeds the plain bound");
    CHECK(strassen_error_bound(2048, 64) > strassen_error_bound(1024, 64), "Strassen's bound grows with n");
}

static double max_error_vs_reference(const Matrix& A, const Matrix& B, const Matrix& C, int n) {
    double worst = 0.0;
    std::vector<long double> row;
    for (int i = 0; i < n; ++i) {
        matrix_row_reference(A, B, n, i, row);
        for (int j = 0; j < n; ++j)
            worst = std::max(worst, static_cast<double>(std::fabs(C[static_cast<std::size_t>(i) * n + j] - row[j])));
    }
    return worst;
}

static void test_matrix_error_bounds() {
    // The measured rounding error must stay below the rigorous bounds, and Strassen's error must
    // grow when the recursion goes deeper (smaller cutoff) but stay far below the bound.
    for (int n : {100, 256, 333, 512}) {
        const Matrix A = random_matrix(n), B = random_matrix(n);
        Matrix C(A.size());
        mm_loops(A, B, C, n);
        CHECK(max_error_vs_reference(A, B, C, n) <= plain_error_bound(n), "loops within the plain bound, n=" << n);
        mm_recursive(A, B, C, n, 16);
        CHECK(max_error_vs_reference(A, B, C, n) <= plain_error_bound(n), "8-way within the plain bound, n=" << n);
        for (int cutoff : {64, 16, 4}) {
            multiply_strassen(A, B, C, n, cutoff);
            const double error = max_error_vs_reference(A, B, C, n);
            CHECK(error <= strassen_error_bound(n, cutoff), "Strassen within Higham's bound, n=" << n << " cutoff=" << cutoff);
            CHECK(error < 1e-9, "Strassen error is tiny on random data, n=" << n << " cutoff=" << cutoff);
        }
    }
}

static void test_matrix_exact_on_integers() {
    // Integer entries make every product and sum exact in double (no rounding), so all three
    // algorithms must give exactly the same matrix, including after Strassen's padding (n = 500).
    std::uniform_int_distribution<int> small(-3, 3);
    for (int n : {64, 256, 500}) {
        Matrix A(static_cast<std::size_t>(n) * n), B(A.size()), expected(A.size()), C(A.size());
        for (double& x : A) x = small(rng);
        for (double& x : B) x = small(rng);
        mm_loops(A, B, expected, n);
        mm_recursive(A, B, C, n, 8);
        CHECK(C == expected, "8-way recursion exact on integers, n=" << n);
        for (int cutoff : {2, 8, 64}) {
            multiply_strassen(A, B, C, n, cutoff);
            CHECK(C == expected, "Strassen exact on integers, n=" << n << " cutoff=" << cutoff);
        }
    }
}

int main() {
    test_polynomial_worked_example();
    test_polynomial_special_cases();
    test_polynomial_all_sizes();
    test_polynomial_large_by_evaluation();
    test_matrix_known_values();
    test_matrix_special_cases();
    test_matrix_all_sizes();
    test_matrix_larger();
    test_matrix_algebra();
    test_ntt_reference();
    test_reference_detects_errors();
    test_ntt_large_exact();
    test_higher_coefficients();
    test_mod61();
    test_matrix_reference_tools();
    test_matrix_error_bounds();
    test_matrix_exact_on_integers();

    std::cout << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
