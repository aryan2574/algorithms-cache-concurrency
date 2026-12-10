// Independent references and error bounds, used to check the algorithms of algorithms.hpp at
// sizes where the obvious reference (schoolbook, loops) is too slow. Nothing here is benchmarked.
//
//   Polynomials
//     ntt_multiply_exact   O(n log n) exact product with the number-theoretic transform (NTT)
//                          modulo two primes and the Chinese remainder theorem. It shares no code
//                          with schoolbook / 4-way / Karatsuba, and it checks EVERY coefficient.
//     poly_eval_mod61      value of a polynomial modulo the Mersenne prime 2^61 - 1
//     karatsuba_overflow_bound   worst-case size of an intermediate int64 value
//
//   Matrices
//     matrix_row_reference one row of C = A B in long double (64-bit mantissa, 2^11 times finer
//                          than double), for measuring the rounding error of a double result
//     plain_error_bound / strassen_error_bound   rigorous bounds on that error (max norm)
//
// The theory behind the bounds is written down in the experiment README (section 7).
//
// Compiler: GCC or Clang (built and run on WSL2 Ubuntu). Two things used here are not standard C++
// and are checked below, so that another compiler stops with a clear error:
//   - unsigned __int128 (mul_mod61): GCC and Clang on 64-bit targets, not MSVC;
//   - a long double finer than double (the matrix reference rows): 80-bit on x86-64 GCC / Clang.
//     On MSVC long double is the same as double; the reference rows would then be no better than
//     the result they check, and the measured rounding error would be silently meaningless.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "algorithms.hpp"

#if !defined(__SIZEOF_INT128__)
#error "reference.hpp needs unsigned __int128 (GCC or Clang on a 64-bit target); MSVC is not supported"
#endif
static_assert(std::numeric_limits<long double>::digits > std::numeric_limits<double>::digits,
              "reference.hpp needs a long double finer than double for the matrix reference rows "
              "(80-bit on x86-64 GCC / Clang; on MSVC long double is the same as double)");

namespace rec {

// ------------------------------------------------------------------------------------------
// Polynomials: exact reference with the number-theoretic transform
// ------------------------------------------------------------------------------------------

inline std::uint64_t pow_mod(std::uint64_t base, std::uint64_t exponent, std::uint64_t mod) {
    std::uint64_t result = 1;
    base %= mod;
    while (exponent > 0) {
        if (exponent & 1) result = result * base % mod;
        base = base * base % mod;
        exponent >>= 1;
    }
    return result;
}

// In-place NTT of a (length = a power of two dividing mod - 1) modulo the prime `mod` with
// primitive root `g`. invert = true computes the inverse transform (including the 1/n factor).
inline void ntt(std::vector<std::uint32_t>& a, bool invert, std::uint32_t mod, std::uint32_t g) {
    const std::size_t n = a.size();
    for (std::size_t i = 1, j = 0; i < n; ++i) {  // bit-reversal permutation
        std::size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    std::vector<std::uint32_t> roots(n / 2 + 1);
    for (std::size_t len = 2; len <= n; len <<= 1) {
        std::uint64_t w = pow_mod(g, (mod - 1) / len, mod);
        if (invert) w = pow_mod(w, mod - 2, mod);
        const std::size_t half = len / 2;
        roots[0] = 1;
        for (std::size_t k = 1; k < half; ++k) roots[k] = static_cast<std::uint32_t>(roots[k - 1] * w % mod);
        for (std::size_t start = 0; start < n; start += len) {
            for (std::size_t k = 0; k < half; ++k) {
                const std::uint32_t u = a[start + k];
                const std::uint32_t v = static_cast<std::uint32_t>(
                    static_cast<std::uint64_t>(a[start + k + half]) * roots[k] % mod);
                a[start + k] = u + v >= mod ? u + v - mod : u + v;
                a[start + k + half] = u >= v ? u - v : u + mod - v;
            }
        }
    }
    if (invert) {
        const std::uint64_t inv_n = pow_mod(n, mod - 2, mod);
        for (auto& x : a) x = static_cast<std::uint32_t>(x * inv_n % mod);
    }
}

// Product of a and b with every coefficient reduced modulo `mod`.
inline std::vector<std::uint32_t> ntt_multiply_mod(const Poly& a, const Poly& b, std::uint32_t mod,
                                                   std::uint32_t g) {
    const std::size_t result_size = a.size() + b.size() - 1;
    std::size_t size = 1;
    while (size < result_size) size <<= 1;
    if ((mod - 1) % size != 0) throw std::runtime_error("polynomial too long for this NTT prime");
    auto reduce = [mod](std::int64_t v) {
        const std::int64_t r = v % static_cast<std::int64_t>(mod);
        return static_cast<std::uint32_t>(r < 0 ? r + mod : r);
    };
    std::vector<std::uint32_t> fa(size, 0), fb(size, 0);
    for (std::size_t i = 0; i < a.size(); ++i) fa[i] = reduce(a[i]);
    for (std::size_t i = 0; i < b.size(); ++i) fb[i] = reduce(b[i]);
    ntt(fa, false, mod, g);
    ntt(fb, false, mod, g);
    for (std::size_t i = 0; i < size; ++i)
        fa[i] = static_cast<std::uint32_t>(static_cast<std::uint64_t>(fa[i]) * fb[i] % mod);
    ntt(fa, true, mod, g);
    fa.resize(result_size);
    return fa;
}

constexpr std::uint32_t kNttMod1 = 998244353;  // 119 * 2^23 + 1, root 3: lengths up to 2^23
constexpr std::uint32_t kNttMod2 = 469762049;  // 7 * 2^26 + 1,   root 3: lengths up to 2^26
// Largest |coefficient| the two-prime reference can represent exactly: (mod1 * mod2 - 1) / 2.
constexpr std::int64_t kNttExactLimit =
    (static_cast<std::int64_t>(kNttMod1) * static_cast<std::int64_t>(kNttMod2) - 1) / 2;

// Exact product a * b (coefficients in int64) computed in O(n log n). Valid if every coefficient
// of the true product has absolute value <= kNttExactLimit (about 2.3e17) and the product has at
// most 2^23 coefficients; otherwise throws. For the integers in [-100, 100] used in the
// experiment the limit holds for every n up to 2^23 / 2.
inline Poly ntt_multiply_exact(const Poly& a, const Poly& b) {
    const std::vector<std::uint32_t> r1 = ntt_multiply_mod(a, b, kNttMod1, 3);
    const std::vector<std::uint32_t> r2 = ntt_multiply_mod(a, b, kNttMod2, 3);
    const std::int64_t m1 = kNttMod1, m2 = kNttMod2, product = m1 * m2;
    const std::uint64_t inv_m1_mod_m2 = pow_mod(kNttMod1 % kNttMod2, kNttMod2 - 2, kNttMod2);
    Poly out(r1.size());
    for (std::size_t i = 0; i < out.size(); ++i) {
        // x = r1 + m1 * t with t chosen so that x = r2 (mod m2); x lies in [0, m1 * m2).
        const std::uint64_t diff = (static_cast<std::uint64_t>(r2[i]) + kNttMod2 - r1[i] % kNttMod2) % kNttMod2;
        const std::uint64_t t = diff * inv_m1_mod_m2 % kNttMod2;
        std::int64_t x = static_cast<std::int64_t>(r1[i]) + m1 * static_cast<std::int64_t>(t);
        if (x > product / 2) x -= product;  // centre: coefficients may be negative
        out[i] = x;
    }
    return out;
}

// ------------------------------------------------------------------------------------------
// Polynomials: evaluation modulo 2^61 - 1 and the int64 overflow bound
// ------------------------------------------------------------------------------------------

constexpr std::uint64_t kMersenne61 = (std::uint64_t{1} << 61) - 1;

inline std::uint64_t mul_mod61(std::uint64_t a, std::uint64_t b) {
    const unsigned __int128 t = static_cast<unsigned __int128>(a) * b;
    std::uint64_t r = static_cast<std::uint64_t>(t & kMersenne61) + static_cast<std::uint64_t>(t >> 61);
    r = (r & kMersenne61) + (r >> 61);
    return r >= kMersenne61 ? r - kMersenne61 : r;
}

// Value of the polynomial at x modulo 2^61 - 1 (Horner). x < 2^61 - 1. Negative coefficients are
// reduced into [0, p). Two different polynomials of degree d agree at a random x with
// probability at most d / (2^61 - 1), about 2e-12 for d = 2^22 (Schwartz-Zippel lemma).
inline std::uint64_t poly_eval_mod61(const Poly& a, std::uint64_t x) {
    std::uint64_t v = 0;
    for (std::size_t i = a.size(); i-- > 0;) {
        const std::int64_t c = a[i];
        const std::uint64_t cm = c >= 0 ? static_cast<std::uint64_t>(c) % kMersenne61
                                        : kMersenne61 - static_cast<std::uint64_t>(-c) % kMersenne61;
        v = mul_mod61(v, x) + cm;
        if (v >= kMersenne61) v -= kMersenne61;
    }
    return v;
}

// Worst-case absolute value of any int64 intermediate in poly_karatsuba for two polynomials of n
// coefficients in [-B, B], as a long double (so it cannot itself overflow).
//   After d levels of splitting, the operands are sums of up to 2^d original coefficients, so
//   they are at most 2^d B; their product has at most n / 2^d terms per coefficient, each at most
//   (2^d B)^2. So a product coefficient is at most n B^2 2^d. The recombination
//   z1 = (a0 + a1)(b0 + b1) - z0 - z2 adds at most a factor 3 (we use 4 to be safe).
// The recursion depth d is the number of halvings until the length is <= cutoff.
// For the plain algorithms (schoolbook, 4-way) the bound is simply n B^2.
inline long double karatsuba_overflow_bound(std::int64_t n, int cutoff, std::int64_t B) {
    int levels = 0;
    for (std::int64_t len = n; len > cutoff; len = len - len / 2) ++levels;
    return 4.0L * static_cast<long double>(n) * static_cast<long double>(B) * static_cast<long double>(B) *
           std::ldexp(1.0L, levels);
}

inline long double plain_overflow_bound(std::int64_t n, std::int64_t B) {
    return static_cast<long double>(n) * static_cast<long double>(B) * static_cast<long double>(B);
}

// ------------------------------------------------------------------------------------------
// Matrices: long double reference rows and rounding error bounds
// ------------------------------------------------------------------------------------------

// Unit roundoff of IEEE double with round-to-nearest.
constexpr double kUnitRoundoff = 1.1102230246251565e-16;  // 2^-53

// Row i of C = A B for n x n row-major matrices, accumulated in long double in the same order
// (increasing k) as the standard algorithm. out has n entries.
inline void matrix_row_reference(const Matrix& A, const Matrix& B, int n, int i, std::vector<long double>& out) {
    out.assign(static_cast<std::size_t>(n), 0.0L);
    for (int k = 0; k < n; ++k) {
        const long double a = A[static_cast<std::size_t>(i) * n + k];
        const double* b_row = B.data() + static_cast<std::size_t>(k) * n;
        for (int j = 0; j < n; ++j) out[j] += a * b_row[j];
    }
}

// Rigorous bound on |c_ij(computed) - c_ij(true)| for the standard algorithm (and the 8-way
// recursion, which adds the n products of an entry one after the other) when |a|, |b| <= 1:
//   |error| <= gamma_n * sum |a_ik| |b_kj| <= gamma_n * n,   gamma_n = n u / (1 - n u).
inline double plain_error_bound(int n) {
    const double nu = n * kUnitRoundoff;
    return nu / (1.0 - nu) * n;
}

// The size and base-case size Strassen actually works with for an n x n product (see
// multiply_strassen): n is padded with zeros to p = c * 2^levels, the base case is c x c.
struct StrassenShape {
    int padded;
    int base;
    int levels;
};
inline StrassenShape strassen_shape(int n, int cutoff) {
    int c = n, levels = 0;
    while (c > cutoff) {
        c = (c + 1) / 2;
        ++levels;
    }
    return {c << levels, c, levels};
}

// Higham, "Accuracy and Stability of Numerical Algorithms", 2nd ed., Theorem 23.2: for Strassen's
// method on p x p matrices with the conventional algorithm for blocks of size n0,
//   max|C_computed - C| <= [ (p / n0)^(log2 12) (n0^2 + 5 n0) - 5 p ] u  max|A| max|B|  + O(u^2).
// Here max|A|, max|B| <= 1. The bound grows like n^(log2 12) = n^3.585, much faster than
// the n^2 u of the standard algorithm; the measured error is far below it, but both are reported.
inline double strassen_error_bound(int n, int cutoff) {
    const StrassenShape s = strassen_shape(n, cutoff);
    const double ratio = static_cast<double>(s.padded) / s.base;
    const double bound = std::pow(ratio, std::log2(12.0)) * (static_cast<double>(s.base) * s.base + 5.0 * s.base) -
                         5.0 * s.padded;
    return bound * kUnitRoundoff;
}

}  // namespace rec
