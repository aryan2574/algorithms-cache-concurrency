// Correctness tests for experiment 03. Every algorithm is checked against an independent,
// obviously-correct reference on many sizes (including odd and non-power-of-two sizes) and on
// special inputs. Run: ./recursive_tests   (exit status 0 = all passed)

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>

#include "algorithms.hpp"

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

    std::cout << checks << " checks, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
