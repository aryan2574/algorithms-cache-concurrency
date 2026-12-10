// Result verification at large sizes for experiment 03 (not a benchmark: nothing is timed).
//
// Usage:
//   recursive_verify poly   <variant> <n> [cutoff=32] [max_coefficient=100]
//   recursive_verify matrix <variant> <n> [cutoff=64]
//
//   poly variants:   poly_schoolbook poly_recursive poly_karatsuba
//   matrix variants: mm_loops mm_recursive mm_strassen
//
// Prints a CSV header and one row, and exits with status 0 only if every check passed
// (1 = a check failed, 2 = the request itself is not valid, for example an int64 overflow).
//
// ---- poly: is the product exactly right? ------------------------------------------------------
// Two polynomials of n int64 coefficients in [-B, B] (B = max_coefficient) are multiplied by the
// variant. The result is compared
//   1. with an independent exact product from the number-theoretic transform (reference.hpp),
//      coefficient by coefficient: `vs_ntt_mismatches` must be 0;
//   2. for n <= 16384 also with schoolbook (`vs_schoolbook_mismatches`, -1 = not run), which
//      validates the NTT reference itself;
//   3. at 6 points x modulo 2^61 - 1 (x = 1, x = -1 and four random points): p(x) = a(x) b(x).
// Before multiplying, the worst-case size of every int64 intermediate value is computed
// (`overflow_bound`); if it does not fit in int64 the program refuses to run (exit 2), because the
// result would be silently wrong. `max_abs_result` is the largest |coefficient| actually found.
//
// ---- matrix: how large is the rounding error, and is the product right everywhere? -----------
// (a) Accuracy. A, B uniform in [-1, 1]. Rows of C (all rows if n <= 512, otherwise 16 random
//     rows) are recomputed in long double (`matrix_row_reference`); `max_abs_err` and `rms_err`
//     are the largest and the root-mean-square deviation of the double result on those rows.
//     `error_bound` is the rigorous worst-case bound for the variant (plain: gamma_n n; Strassen:
//     Higham's Theorem 23.2) and `err_over_bound` = max_abs_err / error_bound must be <= 1.
//     `err_over_nu` = max_abs_err / (n u) shows the error in units of the standard n u scale.
// (b) Exactness on integers. A, B with integer entries in [-3, 3]: every computation is then exact
//     in double, so C must be exactly right. All n^2 entries are tested with `freivalds_vectors`
//     random 0/1 vectors r: C r = A (B r) must hold exactly (a wrong C passes one vector with
//     probability <= 1/2, so a wrong entry survives all of them with probability <= 2^-20).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "algorithms.hpp"
#include "reference.hpp"

using namespace rec;

namespace {

constexpr int kStatusFailed = 1;
constexpr int kStatusInvalid = 2;
constexpr int kEvalPoints = 6;
constexpr int kFreivaldsVectors = 20;
constexpr int kSchoolbookMaxN = 16384;
constexpr int kSampleRows = 16;
constexpr int kAllRowsMaxN = 512;

int usage(const char* program) {
    std::cerr << "Usage: " << program << " poly   <poly_schoolbook|poly_recursive|poly_karatsuba> <n> [cutoff=32] [max_coefficient=100]\n"
              << "       " << program << " matrix <mm_loops|mm_recursive|mm_strassen> <n> [cutoff=64]\n";
    return kStatusInvalid;
}

// ------------------------------------------------------------------------------------------ poly

int verify_poly(const std::string& variant, int n, int cutoff, std::int64_t B) {
    if (variant != "poly_schoolbook" && variant != "poly_recursive" && variant != "poly_karatsuba") {
        std::cerr << "unknown polynomial variant '" << variant << "'\n";
        return kStatusInvalid;
    }
    const bool karatsuba = variant == "poly_karatsuba";
    const long double bound = karatsuba ? karatsuba_overflow_bound(n, cutoff, B) : plain_overflow_bound(n, B);
    if (bound >= 9.2e18L) {
        std::cerr << "refusing to run: a worst-case intermediate value of " << static_cast<double>(bound)
                  << " does not fit in int64 (max 9.22e18). Use a smaller n, cutoff or max_coefficient.\n";
        return kStatusInvalid;
    }

    std::mt19937_64 rng(777);
    std::uniform_int_distribution<std::int64_t> coefficient(-B, B);
    Poly a(n), b(n);
    for (auto& x : a) x = coefficient(rng);
    for (auto& x : b) x = coefficient(rng);

    Poly product;
    if (variant == "poly_schoolbook") product = poly_schoolbook(a, b);
    else if (variant == "poly_recursive") product = poly_recursive(a, b, cutoff);
    else product = poly_karatsuba(a, b, cutoff);

    bool ok = product.size() == static_cast<std::size_t>(2) * n - 1;
    std::int64_t max_abs = 0;
    for (std::int64_t c : product) max_abs = std::max<std::int64_t>(max_abs, c < 0 ? -c : c);

    // 1. exact comparison with the NTT product (needs the true coefficients below ~2.3e17)
    long long vs_ntt = -1;
    if (ok && plain_overflow_bound(n, B) <= static_cast<long double>(kNttExactLimit)) {
        const Poly reference = ntt_multiply_exact(a, b);
        vs_ntt = 0;
        for (std::size_t i = 0; i < reference.size(); ++i) vs_ntt += reference[i] != product[i];
        ok = ok && vs_ntt == 0;
    } else if (ok) {
        std::cerr << "note: coefficients may exceed the NTT reference range; exact comparison skipped\n";
    }

    // 2. exact comparison with schoolbook for small n
    long long vs_school = -1;
    if (ok && n <= kSchoolbookMaxN) {
        const Poly reference = poly_schoolbook(a, b);
        vs_school = 0;
        for (std::size_t i = 0; i < reference.size(); ++i) vs_school += reference[i] != product[i];
        ok = ok && vs_school == 0;
    }

    // 3. evaluation modulo 2^61 - 1: x = 1, x = -1 and random points
    int eval_ok = 0;
    for (int t = 0; ok && t < kEvalPoints; ++t) {
        std::uint64_t x;
        if (t == 0) x = 1;
        else if (t == 1) x = kMersenne61 - 1;  // -1
        else x = 2 + rng() % (kMersenne61 - 4);
        const std::uint64_t want = mul_mod61(poly_eval_mod61(a, x), poly_eval_mod61(b, x));
        if (poly_eval_mod61(product, x) == want) ++eval_ok;
    }
    ok = ok && eval_ok == kEvalPoints;
    if (!ok && product.size() != static_cast<std::size_t>(2) * n - 1) std::cerr << "wrong result length\n";

    std::printf("n,algorithm,cutoff,max_coefficient,max_abs_result,overflow_bound,vs_ntt_mismatches,"
                "vs_schoolbook_mismatches,eval_points_ok,status\n");
    std::printf("%d,%s,%d,%lld,%lld,%.3e,%lld,%lld,%d,%s\n", n, variant.c_str(),
                variant == "poly_schoolbook" ? 0 : cutoff, static_cast<long long>(B),
                static_cast<long long>(max_abs), static_cast<double>(bound), vs_ntt, vs_school, eval_ok,
                ok ? "ok" : "FAIL");
    return ok ? 0 : kStatusFailed;
}

// ---------------------------------------------------------------------------------------- matrix

void multiply(const std::string& variant, const Matrix& A, const Matrix& B, Matrix& C, int n, int cutoff) {
    if (variant == "mm_loops") mm_loops(A, B, C, n);
    else if (variant == "mm_recursive") mm_recursive(A, B, C, n, cutoff);
    else multiply_strassen(A, B, C, n, cutoff);
}

// y = M x for an n x n row-major matrix.
std::vector<double> matvec(const Matrix& M, const std::vector<double>& x, int n) {
    std::vector<double> y(n, 0.0);
    for (int i = 0; i < n; ++i) {
        const double* row = M.data() + static_cast<std::size_t>(i) * n;
        double sum = 0.0;
        for (int j = 0; j < n; ++j) sum += row[j] * x[j];
        y[i] = sum;
    }
    return y;
}

int verify_matrix(const std::string& variant, int n, int cutoff) {
    if (variant != "mm_loops" && variant != "mm_recursive" && variant != "mm_strassen") {
        std::cerr << "unknown matrix variant '" << variant << "'\n";
        return kStatusInvalid;
    }
    const std::size_t size = static_cast<std::size_t>(n) * n;
    std::mt19937_64 rng(4242);
    Matrix A(size), B(size), C(size);

    // (a) accuracy on random doubles in [-1, 1]
    std::uniform_real_distribution<double> real(-1.0, 1.0);
    for (double& x : A) x = real(rng);
    for (double& x : B) x = real(rng);
    multiply(variant, A, B, C, n, cutoff);

    std::vector<int> rows;
    if (n <= kAllRowsMaxN) {
        for (int i = 0; i < n; ++i) rows.push_back(i);
    } else {
        std::vector<int> all(n);
        for (int i = 0; i < n; ++i) all[i] = i;
        std::shuffle(all.begin(), all.end(), rng);
        rows.assign(all.begin(), all.begin() + kSampleRows);
        std::sort(rows.begin(), rows.end());
    }
    double max_err = 0.0, sum_sq = 0.0, max_ref = 0.0;
    std::size_t count = 0;
    std::vector<long double> ref;
    for (int i : rows) {
        matrix_row_reference(A, B, n, i, ref);
        for (int j = 0; j < n; ++j) {
            const double err = static_cast<double>(std::fabs(static_cast<long double>(C[static_cast<std::size_t>(i) * n + j]) - ref[j]));
            max_err = std::max(max_err, err);
            max_ref = std::max(max_ref, static_cast<double>(std::fabs(ref[j])));
            sum_sq += err * err;
            ++count;
        }
    }
    const double rms = std::sqrt(sum_sq / static_cast<double>(count));
    const double bound = variant == "mm_strassen" ? strassen_error_bound(n, cutoff) : plain_error_bound(n);
    bool ok = max_err <= bound;

    // (b) exactness on small integers, all entries, by Freivalds' test with exact arithmetic
    std::uniform_int_distribution<int> small(-3, 3);
    for (double& x : A) x = small(rng);
    for (double& x : B) x = small(rng);
    multiply(variant, A, B, C, n, cutoff);
    int vectors_ok = 0;
    for (int t = 0; t < kFreivaldsVectors; ++t) {
        std::vector<double> r(n);
        for (double& x : r) x = static_cast<double>(rng() & 1);
        const std::vector<double> left = matvec(C, r, n);
        const std::vector<double> right = matvec(A, matvec(B, r, n), n);
        bool same = true;
        for (int i = 0; i < n && same; ++i) same = left[i] == right[i];  // exact: all values are integers < 2^53
        vectors_ok += same;
    }
    ok = ok && vectors_ok == kFreivaldsVectors;

    std::printf("n,algorithm,cutoff,rows_checked,max_abs_err,rms_err,max_abs_ref,err_over_nu,error_bound,"
                "err_over_bound,exact_vectors_ok,exact_vectors,status\n");
    std::printf("%d,%s,%d,%zu,%.4e,%.4e,%.4f,%.4f,%.4e,%.3e,%d,%d,%s\n", n, variant.c_str(),
                variant == "mm_loops" ? 0 : cutoff, rows.size(), max_err, rms, max_ref,
                max_err / (n * kUnitRoundoff), bound, max_err / bound, vectors_ok, kFreivaldsVectors,
                ok ? "ok" : "FAIL");
    return ok ? 0 : kStatusFailed;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 4) return usage(argv[0]);
    const std::string problem = argv[1], variant = argv[2];
    const int n = std::atoi(argv[3]);
    if (n < 1) return usage(argv[0]);
    if (problem == "poly") {
        const int cutoff = argc > 4 ? std::atoi(argv[4]) : 32;
        const std::int64_t B = argc > 5 ? std::atoll(argv[5]) : 100;
        if (cutoff < 1 || B < 1) return usage(argv[0]);
        return verify_poly(variant, n, cutoff, B);
    }
    if (problem == "matrix") {
        const int cutoff = argc > 4 ? std::atoi(argv[4]) : 64;
        if (cutoff < 1) return usage(argv[0]);
        return verify_matrix(variant, n, cutoff);
    }
    return usage(argv[0]);
}
