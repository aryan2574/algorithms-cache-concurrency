// Benchmark for experiment 03: recursive matrix multiplication (8-way and Strassen) and
// polynomial multiplication (schoolbook, 4-way and Karatsuba). The algorithms are in algorithms.hpp.
//
// Usage: recursive_algorithms <variant> <n> [repetitions=7] [cutoff]
//   recursive_algorithms mm_strassen 1024 5 64
//   recursive_algorithms poly_karatsuba 65536 5 32
//
// Variants
//   matrices (n x n, double):  mm_naive  mm_loops  mm_recursive  mm_strassen
//   polynomials (n coefficients each, int64):  poly_schoolbook  poly_recursive  poly_karatsuba
// cutoff = size at which the recursion stops and plain loops take over (default 64 for matrices,
// 32 for polynomials). It is ignored (printed as 0) by the versions without recursion.
//
// Output (one CSV row, same columns as the other experiments so the shared scripts work):
//   n,algorithm,tile_size,repetitions,median_ms,gflops,checksum
// tile_size holds the cutoff. gflops is the *effective* rate: the work of the standard algorithm
// (2 n^3 for matrices, 2 n^2 for polynomials) divided by the time. A faster algorithm therefore
// shows a rate that keeps growing with n instead of staying flat.
// checksum = sum of all result entries (exactly the same for all polynomial versions; equal up to
// rounding for the matrix versions).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <vector>

#include "algorithms.hpp"

using namespace rec;

// Run `work` once to warm up, then `repetitions` times. Returns the median in ms.
template <typename Work>
double median_ms(Work work, int repetitions) {
    work();
    std::vector<double> times;
    for (int r = 0; r < repetitions; ++r) {
        const auto start = std::chrono::steady_clock::now();
        work();
        const auto stop = std::chrono::steady_clock::now();
        times.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

// Check C = A * B without computing the product a second time (Freivalds): for a random vector r,
// C r must equal A (B r). Costs O(n^2). A wrong C passes only with negligible probability.
static bool matrix_product_ok(const Matrix& A, const Matrix& B, const Matrix& C, int n,
                              std::mt19937_64& rng) {
    std::uniform_real_distribution<double> d(-1.0, 1.0);
    std::vector<double> r(n), br(n, 0.0), abr(n, 0.0), cr(n, 0.0);
    for (double& x : r) x = d(rng);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) br[i] += B[static_cast<std::size_t>(i) * n + j] * r[j];
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) abr[i] += A[static_cast<std::size_t>(i) * n + j] * br[j];
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) cr[i] += C[static_cast<std::size_t>(i) * n + j] * r[j];
    double scale = 1.0, worst = 0.0;
    for (int i = 0; i < n; ++i) {
        scale = std::max(scale, std::abs(abr[i]));
        worst = std::max(worst, std::abs(abr[i] - cr[i]));
    }
    return worst <= 1e-9 * scale;
}

int main(int argc, char* argv[]) {
    const std::string variant = argc > 1 ? argv[1] : "";
    const int n = argc > 2 ? std::atoi(argv[2]) : 0;
    const int repetitions = argc > 3 ? std::atoi(argv[3]) : 7;
    const bool is_matrix = variant.rfind("mm_", 0) == 0;
    const int default_cutoff = is_matrix ? 64 : 32;
    const int cutoff = argc > 4 ? std::atoi(argv[4]) : default_cutoff;

    const bool known = variant == "mm_naive" || variant == "mm_loops" || variant == "mm_recursive" ||
                       variant == "mm_strassen" || variant == "poly_schoolbook" ||
                       variant == "poly_recursive" || variant == "poly_karatsuba";
    if (!known || n < 1 || repetitions < 1 || cutoff < 1) {
        std::cerr << "Usage: " << argv[0] << " <variant> <n> [repetitions=7] [cutoff]\n"
                  << "  matrices:    mm_naive mm_loops mm_recursive mm_strassen (default cutoff 64)\n"
                  << "  polynomials: poly_schoolbook poly_recursive poly_karatsuba (default cutoff 32)\n";
        return 1;
    }
    const bool uses_cutoff = variant == "mm_recursive" || variant == "mm_strassen" ||
                             variant == "poly_recursive" || variant == "poly_karatsuba";

    std::mt19937_64 rng(12345);  // same seed every run: all versions see the same input
    double ms = 0.0, checksum = 0.0, work = 0.0;

    if (is_matrix) {
        const std::size_t size = static_cast<std::size_t>(n) * n;
        std::uniform_real_distribution<double> random_value(-1.0, 1.0);
        Matrix A(size), B(size), C(size);
        for (double& x : A) x = random_value(rng);
        for (double& x : B) x = random_value(rng);

        auto multiply = [&]() {
            if (variant == "mm_naive") mm_naive(A, B, C, n);
            else if (variant == "mm_loops") mm_loops(A, B, C, n);
            else if (variant == "mm_recursive") mm_recursive(A, B, C, n, cutoff);
            else multiply_strassen(A, B, C, n, cutoff);
        };

        // Correctness before timing: Freivalds for every size, and for n <= 512 also an exact
        // comparison with the standard loops.
        multiply();
        if (!matrix_product_ok(A, B, C, n, rng)) {
            std::cerr << "Wrong result for " << variant << " (Freivalds check)\n";
            return 1;
        }
        if (n <= 512) {
            Matrix reference(size);
            mm_loops(A, B, reference, n);
            for (std::size_t x = 0; x < size; ++x) {
                if (std::abs(C[x] - reference[x]) > 1e-9) {
                    std::cerr << "Wrong result for " << variant << " at index " << x << "\n";
                    return 1;
                }
            }
        }

        ms = median_ms(multiply, repetitions);
        checksum = std::accumulate(C.begin(), C.end(), 0.0);
        work = 2.0 * n * n * n;
    } else {
        std::uniform_int_distribution<int> random_coefficient(-100, 100);
        Poly a(n), b(n);
        for (auto& x : a) x = random_coefficient(rng);
        for (auto& x : b) x = random_coefficient(rng);

        auto multiply = [&]() {
            if (variant == "poly_schoolbook") return poly_schoolbook(a, b);
            if (variant == "poly_recursive") return poly_recursive(a, b, cutoff);
            return poly_karatsuba(a, b, cutoff);
        };

        // Correctness before timing: (ab)(x) = a(x) b(x) modulo a prime at a random point
        // (every size), and an exact comparison with schoolbook for n <= 4096.
        const Poly product = multiply();
        const std::int64_t prime = 1'000'000'007;
        for (int t = 0; t < 2; ++t) {
            const std::int64_t x = 2 + static_cast<std::int64_t>(rng() % 1'000'000);
            const std::int64_t want = poly_eval_mod(a, x, prime) * poly_eval_mod(b, x, prime) % prime;
            if (product.size() != static_cast<std::size_t>(2 * n - 1) ||
                poly_eval_mod(product, x, prime) != want) {
                std::cerr << "Wrong result for " << variant << " (evaluation check)\n";
                return 1;
            }
        }
        if (n <= 4096 && product != poly_schoolbook(a, b)) {
            std::cerr << "Wrong result for " << variant << " (differs from schoolbook)\n";
            return 1;
        }

        ms = median_ms([&]() { volatile auto sink = multiply().size(); (void)sink; }, repetitions);
        checksum = static_cast<double>(std::accumulate(product.begin(), product.end(), std::int64_t{0}));
        work = 2.0 * n * n;
    }

    std::cout << "n,algorithm,tile_size,repetitions,median_ms,gflops,checksum\n"
              << std::fixed << std::setprecision(6) << n << ',' << variant << ','
              << (uses_cutoff ? cutoff : 0) << ',' << repetitions << ',' << ms << ','
              << work / (ms * 1e6) << ',' << checksum << '\n';
    return 0;
}
