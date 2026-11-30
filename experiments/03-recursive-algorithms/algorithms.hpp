// Divide-and-conquer algorithms for the two "multiplication" problems of experiment 03.
//
//   Matrices (square n x n, double, row-major):
//     mm_naive       textbook loops i, j, k
//     mm_loops       loops i, k, j (the standard algorithm, cache-friendly order)
//     mm_recursive   8 recursive half-size products             T(n) = 8T(n/2) + O(n^2) = O(n^3)
//     mm_strassen    7 recursive half-size products (Strassen)  T(n) = 7T(n/2) + O(n^2) = O(n^2.807)
//
//   Polynomials (coefficient arrays, index = power of x, int64):
//     poly_schoolbook  two nested loops                         O(n^2)
//     poly_recursive   split in halves, 4 half-size products    T(n) = 4T(n/2) + O(n) = O(n^2)
//     poly_karatsuba   split in halves, 3 half-size products    T(n) = 3T(n/2) + O(n) = O(n^1.585)
//
// Every recursive algorithm stops at `cutoff` and finishes with plain loops. For a fair
// comparison the recursive and the "fast" version of the same problem use the SAME base-case
// loops, so the only difference is the number of recursive calls (8 vs 7, 4 vs 3).

#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rec {

using Matrix = std::vector<double>;
using Poly = std::vector<std::int64_t>;

// ------------------------------------------------------------------------------------------
// Matrices
// ------------------------------------------------------------------------------------------

// C(m x n) += A(m x k) * B(k x n). Loop order i, k, j: the inner loop walks along rows.
// lda / ldb / ldc are the row lengths of the full matrices the blocks live in.
inline void mm_kernel(const double* A, int lda, const double* B, int ldb, double* C, int ldc,
                      int m, int k, int n) {
    for (int i = 0; i < m; ++i) {
        for (int p = 0; p < k; ++p) {
            const double a = A[static_cast<std::size_t>(i) * lda + p];
            const double* b_row = B + static_cast<std::size_t>(p) * ldb;
            double* c_row = C + static_cast<std::size_t>(i) * ldc;
            for (int j = 0; j < n; ++j) c_row[j] += a * b_row[j];
        }
    }
}

// Textbook loops i, j, k: the inner loop walks DOWN a column of B (slow, see experiment 01).
inline void mm_naive(const Matrix& A, const Matrix& B, Matrix& C, int n) {
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            double sum = 0.0;
            for (int k = 0; k < n; ++k) {
                sum += A[static_cast<std::size_t>(i) * n + k] * B[static_cast<std::size_t>(k) * n + j];
            }
            C[static_cast<std::size_t>(i) * n + j] = sum;
        }
    }
}

// Standard algorithm with the cache-friendly loop order.
inline void mm_loops(const Matrix& A, const Matrix& B, Matrix& C, int n) {
    std::fill(C.begin(), C.end(), 0.0);
    mm_kernel(A.data(), n, B.data(), n, C.data(), n, n, n, n);
}

// 8-way recursion. C += A * B, every one of the three dimensions m, k, n is cut in half, which
// gives 2 x 2 x 2 = 8 smaller products: C_ij += A_ip * B_pj for i, j, p in {0, 1}.
// A dimension that is already <= cutoff is not cut. Works for any n (uneven halves).
inline void mm_rec_block(const double* A, int lda, const double* B, int ldb, double* C, int ldc,
                         int m, int k, int n, int cutoff) {
    if (m <= cutoff && k <= cutoff && n <= cutoff) {
        mm_kernel(A, lda, B, ldb, C, ldc, m, k, n);
        return;
    }
    const int m1 = m > cutoff ? m / 2 : m;
    const int k1 = k > cutoff ? k / 2 : k;
    const int n1 = n > cutoff ? n / 2 : n;
    const int ms[2] = {m1, m - m1};
    const int ks[2] = {k1, k - k1};
    const int ns[2] = {n1, n - n1};
    for (int i = 0; i < 2; ++i) {
        if (ms[i] == 0) continue;
        for (int j = 0; j < 2; ++j) {
            if (ns[j] == 0) continue;
            for (int p = 0; p < 2; ++p) {  // p = 0 then 1: C_ij is summed in increasing k order
                if (ks[p] == 0) continue;
                mm_rec_block(A + (i ? static_cast<std::size_t>(m1) * lda : 0) + (p ? k1 : 0), lda,
                             B + (p ? static_cast<std::size_t>(k1) * ldb : 0) + (j ? n1 : 0), ldb,
                             C + (i ? static_cast<std::size_t>(m1) * ldc : 0) + (j ? n1 : 0), ldc,
                             ms[i], ks[p], ns[j], cutoff);
            }
        }
    }
}

inline void mm_recursive(const Matrix& A, const Matrix& B, Matrix& C, int n, int cutoff) {
    std::fill(C.begin(), C.end(), 0.0);
    mm_rec_block(A.data(), n, B.data(), n, C.data(), n, n, n, n, cutoff);
}

// Z = X + sign * Y on h x h blocks (leading dimensions may differ).
inline void block_add(const double* X, int ldx, const double* Y, int ldy, double* Z, int ldz, int h,
                      double sign) {
    for (int i = 0; i < h; ++i) {
        const double* x = X + static_cast<std::size_t>(i) * ldx;
        const double* y = Y + static_cast<std::size_t>(i) * ldy;
        double* z = Z + static_cast<std::size_t>(i) * ldz;
        for (int j = 0; j < h; ++j) z[j] = x[j] + sign * y[j];
    }
}

// C = A * B (not +=) for n x n blocks. n must be a multiple of 2^k with n / 2^k <= cutoff; the
// wrapper multiply_strassen pads the input to such a size.
//
//   M1 = (A11 + A22)(B11 + B22)      C11 = M1 + M4 - M5 + M7
//   M2 = (A21 + A22) B11             C12 = M3 + M5
//   M3 = A11 (B12 - B22)             C21 = M2 + M4
//   M4 = A22 (B21 - B11)             C22 = M1 - M2 + M3 + M6
//   M5 = (A11 + A12) B22
//   M6 = (A21 - A11)(B11 + B12)      7 products instead of 8, 18 additions instead of 4
//   M7 = (A12 - A22)(B21 + B22)
inline void strassen_block(const double* A, int lda, const double* B, int ldb, double* C, int ldc,
                           int n, int cutoff) {
    if (n <= cutoff || n % 2 != 0) {
        for (int i = 0; i < n; ++i) std::fill_n(C + static_cast<std::size_t>(i) * ldc, n, 0.0);
        mm_kernel(A, lda, B, ldb, C, ldc, n, n, n);
        return;
    }
    const int h = n / 2;
    const std::size_t hh = static_cast<std::size_t>(h) * h;
    std::vector<double> buffer(9 * hh);  // S1, S2 and M1..M7, each h x h with leading dimension h
    double* S1 = buffer.data();
    double* S2 = S1 + hh;
    double* M[7];
    for (int q = 0; q < 7; ++q) M[q] = S2 + hh * (q + 1);

    const double *A11 = A, *A12 = A + h;
    const double *A21 = A + static_cast<std::size_t>(h) * lda, *A22 = A21 + h;
    const double *B11 = B, *B12 = B + h;
    const double *B21 = B + static_cast<std::size_t>(h) * ldb, *B22 = B21 + h;

    block_add(A11, lda, A22, lda, S1, h, h, +1);  // M1
    block_add(B11, ldb, B22, ldb, S2, h, h, +1);
    strassen_block(S1, h, S2, h, M[0], h, h, cutoff);

    block_add(A21, lda, A22, lda, S1, h, h, +1);  // M2
    strassen_block(S1, h, B11, ldb, M[1], h, h, cutoff);

    block_add(B12, ldb, B22, ldb, S2, h, h, -1);  // M3
    strassen_block(A11, lda, S2, h, M[2], h, h, cutoff);

    block_add(B21, ldb, B11, ldb, S2, h, h, -1);  // M4
    strassen_block(A22, lda, S2, h, M[3], h, h, cutoff);

    block_add(A11, lda, A12, lda, S1, h, h, +1);  // M5
    strassen_block(S1, h, B22, ldb, M[4], h, h, cutoff);

    block_add(A21, lda, A11, lda, S1, h, h, -1);  // M6
    block_add(B11, ldb, B12, ldb, S2, h, h, +1);
    strassen_block(S1, h, S2, h, M[5], h, h, cutoff);

    block_add(A12, lda, A22, lda, S1, h, h, -1);  // M7
    block_add(B21, ldb, B22, ldb, S2, h, h, +1);
    strassen_block(S1, h, S2, h, M[6], h, h, cutoff);

    double* C11 = C;
    double* C12 = C + h;
    double* C21 = C + static_cast<std::size_t>(h) * ldc;
    double* C22 = C21 + h;
    for (int i = 0; i < h; ++i) {
        const std::size_t r = static_cast<std::size_t>(i) * h;
        double* c11 = C11 + static_cast<std::size_t>(i) * ldc;
        double* c12 = C12 + static_cast<std::size_t>(i) * ldc;
        double* c21 = C21 + static_cast<std::size_t>(i) * ldc;
        double* c22 = C22 + static_cast<std::size_t>(i) * ldc;
        for (int j = 0; j < h; ++j) {
            const double m1 = M[0][r + j], m2 = M[1][r + j], m3 = M[2][r + j], m4 = M[3][r + j];
            const double m5 = M[4][r + j], m6 = M[5][r + j], m7 = M[6][r + j];
            c11[j] = m1 + m4 - m5 + m7;
            c12[j] = m3 + m5;
            c21[j] = m2 + m4;
            c22[j] = m1 - m2 + m3 + m6;
        }
    }
}

// Strassen for any n: pads with zeros to p = c * 2^L >= n (c <= cutoff) so that every level can
// be halved evenly. For n = 2^k nothing is padded. The padding copy is part of the timed work.
inline void multiply_strassen(const Matrix& A, const Matrix& B, Matrix& C, int n, int cutoff) {
    int c = n, levels = 0;
    while (c > cutoff) {
        c = (c + 1) / 2;
        ++levels;
    }
    const int p = c << levels;
    if (p == n) {
        strassen_block(A.data(), n, B.data(), n, C.data(), n, n, cutoff);
        return;
    }
    Matrix PA(static_cast<std::size_t>(p) * p, 0.0), PB(PA.size(), 0.0), PC(PA.size());
    for (int i = 0; i < n; ++i) {
        std::copy_n(A.data() + static_cast<std::size_t>(i) * n, n, PA.data() + static_cast<std::size_t>(i) * p);
        std::copy_n(B.data() + static_cast<std::size_t>(i) * n, n, PB.data() + static_cast<std::size_t>(i) * p);
    }
    strassen_block(PA.data(), p, PB.data(), p, PC.data(), p, p, cutoff);
    for (int i = 0; i < n; ++i) {
        std::copy_n(PC.data() + static_cast<std::size_t>(i) * p, n, C.data() + static_cast<std::size_t>(i) * n);
    }
}

// ------------------------------------------------------------------------------------------
// Polynomials. a[i] is the coefficient of x^i, so {3, 4, 6, 2} is 3 + 4x + 6x^2 + 2x^3.
// The product of polynomials with na and nb coefficients has na + nb - 1 coefficients.
// ------------------------------------------------------------------------------------------

// out[0 .. na + nb - 2] += a * b, two nested loops.
inline void poly_school_add(const std::int64_t* a, int na, const std::int64_t* b, int nb,
                            std::int64_t* out) {
    for (int i = 0; i < na; ++i) {
        const std::int64_t ai = a[i];
        for (int j = 0; j < nb; ++j) out[i + j] += ai * b[j];
    }
}

inline Poly poly_schoolbook(const Poly& a, const Poly& b) {
    Poly out(a.size() + b.size() - 1, 0);
    poly_school_add(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), out.data());
    return out;
}

// 4-way divide and conquer. a = a0 + x^ha a1, b = b0 + x^hb b1, so
// a*b = a0 b0 + x^hb (a0 b1) + x^ha (a1 b0) + x^(ha+hb) (a1 b1): four half-size products that
// are added into `out` at the right offsets. `out` must start at zero. cutoff >= 1.
inline void poly_rec_add(const std::int64_t* a, int na, const std::int64_t* b, int nb,
                         std::int64_t* out, int cutoff) {
    if (na <= cutoff || nb <= cutoff) {
        poly_school_add(a, na, b, nb, out);
        return;
    }
    const int ha = na / 2, hb = nb / 2;
    poly_rec_add(a, ha, b, hb, out, cutoff);
    poly_rec_add(a, ha, b + hb, nb - hb, out + hb, cutoff);
    poly_rec_add(a + ha, na - ha, b, hb, out + ha, cutoff);
    poly_rec_add(a + ha, na - ha, b + hb, nb - hb, out + ha + hb, cutoff);
}

inline Poly poly_recursive(const Poly& a, const Poly& b, int cutoff) {
    Poly out(a.size() + b.size() - 1, 0);
    poly_rec_add(a.data(), static_cast<int>(a.size()), b.data(), static_cast<int>(b.size()), out.data(),
                 std::max(cutoff, 1));
    return out;
}

// Karatsuba for two polynomials with the same number n of coefficients. Writes the 2n - 1
// coefficients of the product to out (overwritten). With a = a0 + x^h a1, b = b0 + x^h b1 and
//   z0 = a0 b0,  z2 = a1 b1,  z1 = (a0 + a1)(b0 + b1) - z0 - z2   (= a0 b1 + a1 b0)
// the product is z0 + x^h z1 + x^(2h) z2: three half-size products instead of four.
inline void karatsuba_equal(const std::int64_t* a, const std::int64_t* b, int n, std::int64_t* out,
                            int cutoff) {
    if (n <= cutoff) {
        std::fill_n(out, 2 * n - 1, 0);
        poly_school_add(a, n, b, n, out);
        return;
    }
    const int h = n / 2;  // low part has h coefficients, high part r = n - h >= h
    const int r = n - h;

    karatsuba_equal(a, b, h, out, cutoff);                 // z0 -> out[0 .. 2h - 2]
    karatsuba_equal(a + h, b + h, r, out + 2 * h, cutoff);  // z2 -> out[2h .. 2n - 2]
    out[2 * h - 1] = 0;                                    // the one slot neither product touches

    std::vector<std::int64_t> sa(a + h, a + n), sb(b + h, b + n);  // a1 + a0, b1 + b0 (r each)
    for (int i = 0; i < h; ++i) {
        sa[i] += a[i];
        sb[i] += b[i];
    }
    std::vector<std::int64_t> z1(2 * r - 1);
    karatsuba_equal(sa.data(), sb.data(), r, z1.data(), cutoff);
    for (int i = 0; i < 2 * h - 1; ++i) z1[i] -= out[i];            // - z0
    for (int i = 0; i < 2 * r - 1; ++i) z1[i] -= out[2 * h + i];    // - z2
    for (int i = 0; i < 2 * r - 1; ++i) out[h + i] += z1[i];        // + x^h z1
}

inline Poly poly_karatsuba(const Poly& a, const Poly& b, int cutoff) {
    const int n = static_cast<int>(std::max(a.size(), b.size()));
    Poly pa(a), pb(b);
    pa.resize(n, 0);
    pb.resize(n, 0);
    Poly out(2 * static_cast<std::size_t>(n) - 1);
    karatsuba_equal(pa.data(), pb.data(), n, out.data(), std::max(cutoff, 1));
    out.resize(a.size() + b.size() - 1);
    return out;
}

// Value of the polynomial at x modulo p (Horner). Used to check a product without computing it
// a second time: (a*b)(x) must equal a(x) * b(x) mod p for every x.
inline std::int64_t poly_eval_mod(const Poly& a, std::int64_t x, std::int64_t p) {
    std::int64_t v = 0;
    for (std::size_t i = a.size(); i-- > 0;) {
        v = (v * x + (a[i] % p + p)) % p;
    }
    return v;
}

}  // namespace rec
