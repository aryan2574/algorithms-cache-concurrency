# Experiment 03: Recursive matrix and polynomial multiplication

**Status:** done. Session 1 measured 2026-11-30, session 2 (larger sizes + verification of the results) 2026-12-09, both Ryzen 5 5500U / WSL2. Short version: [docs/findings.md](../../docs/findings.md). What was asked and when: [docs/agenda.md](../../docs/agenda.md).

**Where to read what.** Sections 1–6 are session 1 (sizes up to n = 4096 and 2¹⁸ coefficients). Section 7 is session 2: the larger sizes (7.1) and the check that the results are *right* at those sizes (7.2–7.4), asked for by the professor on 2026-12-09 ("go for higher numbers and calculations and check the results"; the exact wording was not recorded, see the agenda).

## 1. Question

Professor's task: implement matrix multiplication recursively and polynomial multiplication (a polynomial such as `3 + 4x + 6x² + 2x³` is stored as the coefficient array `{3, 4, 6, 2}`), with tests, and compare the timings with charts.

Two problems, each with three algorithms of the same family:

| | standard | plain divide and conquer | fast divide and conquer |
| --- | --- | --- | --- |
| **Matrices** `C = A·B` (n × n, `double`) | `mm_loops`: loops i, k, j | `mm_recursive`: **8** half-size products | `mm_strassen`: **7** half-size products |
| **Polynomials** `a·b` (n coefficients each, `int64`) | `poly_schoolbook`: two loops | `poly_recursive`: **4** half-size products | `poly_karatsuba`: **3** half-size products |

The question is how much saving one recursive call less per level (8 → 7, 4 → 3) really gives on a real CPU, from which size it pays off, and what the base case (cutoff) does to the comparison.

## 2. Theory

A divide-and-conquer algorithm with `a` sub-problems of size `n/2` and `f(n)` work for splitting and combining has the cost `T(n) = a·T(n/2) + f(n)`. By the Master Theorem, if the leaves dominate, `T(n) = Θ(n^(log₂ a))`.

| Algorithm | Recurrence | Cost |
| --- | --- | --- |
| `mm_loops`, `mm_recursive` | `8T(n/2) + Θ(n²)` | `Θ(n³)` |
| `mm_strassen` | `7T(n/2) + Θ(n²)` | `Θ(n^log₂7) = Θ(n^2.807)` |
| `poly_schoolbook`, `poly_recursive` | `4T(n/2) + Θ(n)` | `Θ(n²)` |
| `poly_karatsuba` | `3T(n/2) + Θ(n)` | `Θ(n^log₂3) = Θ(n^1.585)` |

- **Matrix recursion.** Cut A, B, C into four `n/2 × n/2` blocks: `C₁₁ = A₁₁B₁₁ + A₁₂B₂₁`, … That is 8 products and 4 block additions. Same number of multiply-adds as the loops, so no gain in arithmetic. It does help the cache (Frigo et al.: the blocks fit every cache level at some depth), which is the content of experiment 01.
- **Strassen.** Seven products `M₁ … M₇` of sums and differences of blocks, and `C` is rebuilt from them with additions only (formulas in [`algorithms.hpp`](algorithms.hpp)). 18 block additions instead of 4, but one product less per level, hence the smaller exponent. Needs subtraction (a ring), extra memory (9 blocks of `n/2 × n/2` per level here) and has a weaker rounding-error bound than the standard algorithm.
- **Polynomial recursion.** `a = a₀ + xʰa₁`, `b = b₀ + xʰb₁` gives `ab = a₀b₀ + xʰ(a₀b₁ + a₁b₀) + x²ʰ a₁b₁`: 4 products.
- **Karatsuba.** `a₀b₁ + a₁b₀ = (a₀ + a₁)(b₀ + b₁) − a₀b₀ − a₁b₁`, so 3 products suffice. The same idea as Strassen, one dimension lower.

Worked example (used as a test): `(3 + 4x + 6x² + 2x³)(2 + x) = 6 + 11x + 16x² + 10x³ + 2x⁴`, i.e. `{3,4,6,2} · {2,1} = {6,11,16,10,2}`.

Diagram: [recursion_counts](../../docs/03-recursive-algorithms/diagrams/recursion_counts.png) (sub-problems per recursion depth, 8 vs 7 and 4 vs 3).

## 3. Implementation ([`algorithms.hpp`](algorithms.hpp))

- **Same base case, same cutoff.** Both recursive versions of a problem stop at the same `cutoff` and then run the same plain loops (`mm_kernel`, `poly_school_add`). So the only difference between 8-way and Strassen, and between 4-way and Karatsuba, is the number of recursive calls. Default cutoff: 64 (matrices), 32 (polynomials).
- `mm_recursive` splits all three dimensions in half (any `n`, uneven halves allowed). `mm_strassen` pads with zeros to `c·2^L ≥ n` (no padding at powers of two; the copy is timed). Both sum every element of C in increasing `k` order.
- `poly_karatsuba` works for any length (low half `h = n/2`, high half `n − h`); the sums `a₀ + a₁` are the only temporaries. Integer coefficients in `[-100, 100]`, `int64`, so every polynomial result is **exact** and all three versions must print the same checksum.
- Timing includes everything the algorithm does (Strassen's temporary buffers, Karatsuba's temporaries), not only the arithmetic.

Files of the experiment:

| File | Target | Purpose |
| --- | --- | --- |
| [`algorithms.hpp`](algorithms.hpp) | – | the seven algorithms (unchanged by session 2, so timings of both sessions are comparable) |
| [`main.cpp`](main.cpp) | `recursive_algorithms` | the benchmark: one variant, one size, median time, checks its own result first |
| [`tests.cpp`](tests.cpp) | `recursive_tests` | unit tests (section 4) |
| [`reference.hpp`](reference.hpp) | – | independent references and error bounds: NTT product, evaluation modulo 2⁶¹ − 1, `long double` reference rows, int64 overflow bound, Higham's bound (section 7.2) |
| [`verify.cpp`](verify.cpp) | `recursive_verify` | checks the *results* at large sizes, no timing (section 7) |
| [`benchmark.conf`](benchmark.conf), [`benchmark-large.conf`](benchmark-large.conf) | – | settings of session 1 and of session 2 (the second one only overrides sizes and repetitions) |

## 4. Tests

[`tests.cpp`](tests.cpp) (target `recursive_tests`, **3529 checks, all pass**, about 7 s; 2274 of them are the original tests below, the rest test the verification tools of section 7.2):

- the worked polynomial example, `a·0`, `a·1`, `a·x` (shift), `(1+x)²`, `(1+x)³`, different lengths in both argument orders;
- every polynomial length 1 … 130 against schoolbook, with cutoffs 1, 2, 3, 8, 32 (exact equality); n = 3000 against schoolbook; n = 65536 by the identity `(ab)(x) = a(x)·b(x) mod p` at random points;
- known 2 × 2 product; identity and zero matrices (odd and even sizes); every matrix size 1 … 70 against the textbook i, j, k loops with cutoffs 1, 2, 4, 16, 64 (the 8-way recursion must match to 1e-12, Strassen to 1e-10); sizes 100, 128, 200, 256, 333; associativity `(AB)C = A(BC)` with Strassen.

The 1255 added checks (section 7.2 explains the tools): the NTT product equals schoolbook for every length 1 … 70 with coefficient ranges 100 and 10⁶, for 127, 128, 129, 1000, 4097, and for unequal lengths; Karatsuba (2¹⁷ and 100003 × 70001 coefficients), the 4-way recursion and schoolbook (2¹⁵) equal the NTT product exactly; a single wrong coefficient (first, middle, last) is detected by the NTT comparison and by the evaluation modulo 2⁶¹ − 1 (a verification that cannot fail would prove nothing); Karatsuba and the 4-way recursion are exact with coefficients up to 10⁶, and the int64 overflow bound is never below the largest real value; `mul_mod61` against `__int128`; the `long double` reference rows against the loops; the padded size and base-case size of Strassen; the measured rounding error of loops, 8-way and Strassen (cutoffs 64, 16, 4) stays below the rigorous bounds for n = 100, 256, 333, 512; all three matrix algorithms are *exactly* equal on integer matrices, also for n = 500, where Strassen pads.

Every benchmark run also checks its own result before timing: matrices by Freivalds' test (`C·r = A·(B·r)` for a random `r`, O(n²)) and, for n ≤ 512, element-wise against `mm_loops`; polynomials by evaluation at random points modulo a prime and, for n ≤ 4096, exactly against schoolbook. A wrong result stops the run.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target recursive_tests recursive_algorithms --parallel
./build/experiments/03-recursive-algorithms/recursive_tests
```

## 5. Method

- **Machine:** AMD Ryzen 5 5500U, one thread, L1d 32 KiB, L2 512 KiB, L3 4 MiB, WSL2, g++ 15.2.0 `-O3` without `-march=native`. `environment.txt` is in the results folder.
- **Inputs:** fixed seed; matrices uniform in [-1, 1]; polynomial coefficients uniform integers in [-100, 100].
- **Timing:** one warm-up run, then the median of 7 repetitions (5 from size 1024). Each version in its own process.
- **Sizes:** matrices n = 32 … 4096 (powers of two); polynomials n = 32 … 262144 coefficients.
- **Rate columns:** `gflops` in the CSV is the *effective* rate: the work of the standard algorithm (2n³ or 2n²) divided by the time, so it keeps rising for the faster algorithms.

Session 1, `results/2026-11-30-ryzen5500u-wsl2`: `timings.csv` (matrices), `poly-timings.csv`, `cutoff-sweep.csv`, `environment.txt`.

Session 2, `results/2026-12-09-ryzen5500u-wsl2-large` (section 7): `timings.csv` (matrices n = 256 … 4096, 3 repetitions from 4096), `poly-timings.csv` (n = 2¹⁰ … 2²², 3 repetitions from 2¹⁸; schoolbook and the 4-way recursion only up to 2¹⁸), `poly-verification.csv` and `matrix-accuracy.csv` (results checks), `environment.txt`. Settings: [`benchmark-large.conf`](benchmark-large.conf).

## 6. Results

### 6.1 Time against n

![time against n for both problems](../../docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/overview.png)

Median time (ms), common cutoff (64 for matrices, 32 for polynomials):

| n | loops | 8-way | Strassen | loops / Strassen | 8-way / Strassen |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 4.09 | 3.69 | 3.83 | 1.07 | 0.97 |
| 512 | 32.1 | 36.7 | 30.5 | 1.05 | 1.20 |
| 1024 | 686 | 264 | 235 | 2.92 | 1.12 |
| 2048 | 4948 | 2869 | 1633 | 3.03 | **1.76** |
| 4096 | 37403 | 27852 | 11888 | **3.15** | **2.34** |

| n | schoolbook | 4-way | Karatsuba | schoolbook / Karatsuba | 4-way / Karatsuba |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 64 | 0.0016 | 0.0018 | 0.0014 | 1.20 | 1.33 |
| 256 | 0.029 | 0.030 | 0.013 | 2.24 | 2.34 |
| 1024 | 0.454 | 0.464 | 0.113 | 4.02 | 4.11 |
| 4096 | 7.36 | 7.64 | 1.10 | 6.70 | 6.95 |
| 16384 | 146.7 | 127.6 | 10.1 | 14.5 | 12.6 |
| 65536 | 1946 | 1979 | 90.4 | 21.5 | 21.9 |
| 262144 | 62776 | 31746 | 804 | 78.1 | **39.5** |

### 6.2 Speed-up and crossover

![speed-up of Strassen and Karatsuba](../../docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/speedup.png)

- **Karatsuba** wins from about 64 coefficients (1.2–1.3×) and the speed-up then grows steadily with n: 4× at 1024, 22× at 65536. Below the cutoff both do the same loops (ratio 1.0 at n = 32).
- **Strassen** does not win at small n: from 32 to 256 it is within the ±10% noise of the 8-way recursion (the extra additions cost as much as the saved product). It is clearly faster from **n = 2048** (1.76×) and 2.34× at n = 4096. The 8-way recursion and the loops are about equal up to 512; the loops fall behind the recursion from 1024 (see 6.5).
- Fair like-for-like comparison = "8-way / Strassen" and "4-way / Karatsuba" (same recursion, same base case). The comparison with the standard loops contains extra effects (6.5).

### 6.3 Do the exponents match the theory?

![measured against theoretical exponents](../../docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/exponents.png)

Slope of log(time) against log(n) over the four largest sizes:

| | measured | theory |
| --- | ---: | ---: |
| loops | 3.34 | 3 |
| 8-way recursion | 3.21 | 3 |
| Strassen | 2.86 | 2.807 |
| schoolbook | 2.32 | 2 |
| 4-way recursion | **2.00** | 2 |
| Karatsuba | **1.58** | 1.585 |

Karatsuba and the 4-way recursion match the theory almost exactly. Strassen is close (2.86 against 2.81). The standard loops and the 8-way recursion are above 3 and schoolbook above 2 because memory traffic is part of the cost once the data leaves the cache (6.5); the recursions are less affected.

![time divided by n^3 and n^2](../../docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/normalised.png)

Reading the normalised plot: a curve that is flat has exactly that exponent (4-way and schoolbook at `n²`); a falling curve has a smaller exponent (Karatsuba from the start, Strassen from n = 1024).

### 6.4 The cutoff (base-case size)

![time against the cutoff](../../docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/cutoff_sweep.png)

| Problem, size | best cutoff, plain | best cutoff, fast | best-vs-best speed-up |
| --- | ---: | ---: | ---: |
| matrices n = 1024 | 64 (268 ms) | **32** (208 ms) | 1.29× |
| matrices n = 2048 | 128 (2410 ms) | **32** (1541 ms) | **1.56×** |
| polynomials n = 16384 | 64 (122 ms) | **16** (9.7 ms) | 12.6× |
| polynomials n = 65536 | 64 (1947 ms) | **16** (85.6 ms) | **22.8×** |

- Both curves are U-shaped: too small and the call overhead dominates (for the 4-way polynomial recursion a cutoff of 4 or 8 is even slower than schoolbook: 185 and 164 ms against 118 ms at n = 16384); too large and less of the problem is recursed.
- The fast algorithms want a **smaller cutoff** than the plain ones (32 vs 64–128 for matrices, 16 vs 64 for polynomials): every level they save work, so they should recurse further.
- The conclusions of 6.2 hold with each algorithm at its best cutoff (Strassen is 1.3–1.6× faster than the 8-way recursion at n = 1024–2048; the common-cutoff table gives 1.1–1.8×, the difference is within run-to-run noise plus the cutoff effect). The same configuration (cutoff 64) measured in the sweep and in 6.1 agrees within 4% at n = 1024; at n = 2048 the 8-way recursion differs by 11% (2581 vs 2869 ms), Strassen by 2%.

### 6.5 Effects that are not the algorithm

- **Standard loops at n = 1024:** `mm_loops` jumps from 32 ms (n = 512) to 686 ms, 21× for 8× the work. This is the power-of-two conflict miss effect of [experiment 01](../01-matrix-multiplication/README.md) (a column of B maps into one or two L1 sets). The recursions block the data and avoid it, so "loops / Strassen = 2.9" at n = 1024 mostly measures this effect, not Strassen's arithmetic saving.
- **Schoolbook at n = 262144:** one run of schoolbook takes 62.8 s against 31.7 s for the 4-way recursion, although both do the same number of multiply-adds. The 4 MiB output array and 2 MiB inputs no longer fit in the L3, and the long inner loop streams through memory; the recursion works on small blocks. So the **78×** at the right end of the figure is an upper bound; the like-for-like gain is **39.5×**. This is the same cache-oblivious benefit as in experiment 01 and 02, now for polynomials.
- **Noise:** the same configuration measured twice in one session differs by up to about 10% (n = 2048, 8-way: 2869 vs 2581 ms; schoolbook at n = 16384: 147 vs 118 ms in the sweep). **Correction after session 2:** *between* sessions the matrix timings differ much more (section 7.1.2: the 8-way recursion at n = 1024 took 264 ms in session 1 and 464 ms in session 2), so ratios "8-way / Strassen" are ranges, not single numbers. The polynomial timings reproduce within about 10%.

## 7. Larger sizes and verification of the results (session 2, 2026-12-09)

The professor asked to "go for higher numbers and calculations and check the results". This section does both: larger inputs (7.1) and a check that the larger results are *right* (7.2–7.4). The first session measured speed and checked each result only cheaply (Freivalds for matrices, evaluation at two points modulo 10⁹ + 7 for polynomials, and an exact comparison only up to n = 512 / 4096). Larger inputs make a wrong result less visible and the rounding error of the matrix algorithms larger, so the checks had to become stronger, not just the sizes bigger.

### 7.1 Larger sizes

Same code, same cutoffs (64 and 32), same method; only the sizes changed ([`benchmark-large.conf`](benchmark-large.conf)). Figures: `docs/03-recursive-algorithms/figures/2026-12-09-ryzen5500u-wsl2-large/` (`overview`, `speedup`, `normalised`, `exponents`).

![time against n, session 2](../../docs/03-recursive-algorithms/figures/2026-12-09-ryzen5500u-wsl2-large/overview.png)

#### 7.1.1 Polynomials: up to 2²² = 4 194 304 coefficients

| n | schoolbook (ms) | 4-way (ms) | Karatsuba (ms) | schoolbook / Karatsuba | 4-way / Karatsuba | Karatsuba, time ratio to the half size |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 2¹⁶ = 65 536 | 2102 | 2000 | 94.8 | 22.2 | 21.1 | – |
| 2¹⁷ | 8037 | 7986 | 274.5 | 29.3 | 29.1 | 2.9 |
| 2¹⁸ = 262 144 | 65 757 | 33 436 | 799 | 82.3 | **41.8** | 2.9 |
| 2¹⁹ | – | – | 2410 | – | – | 3.0 |
| 2²⁰ | – | – | 7506 | – | – | 3.1 |
| 2²¹ | – | – | 21 805 | – | – | 2.9 |
| 2²² | – | – | 65 291 | – | – | 3.0 |

- **The factor 3 per doubling holds all the way.** Doubling n multiplies Karatsuba's time by 2.9–3.1 from 2¹⁷ to 2²² (mean 3.0), which is `2^log₂3`. The fitted exponent over the four largest sizes (2¹⁹ … 2²²) is **1.58** (theory 1.585); in session 1 it was 1.58 over 2¹⁵ … 2¹⁸. The larger range confirms it: the exponent does not drift upwards when the data is much larger than the L3 cache (4 MiB; at 2²² the two inputs and the product are 128 MiB).
- **Reproducible.** The three algorithms at 2¹⁶ … 2¹⁸ agree with session 1 within about 8% (Karatsuba at 2¹⁸: 804 ms then, 799 ms now; schoolbook 62.8 s then, 65.8 s now).
- **What it buys.** Karatsuba multiplies two polynomials of 4.2 million coefficients in **65 s**. Schoolbook was not run there: extrapolating its measured 65.8 s at 2¹⁸ with the exponent 2 gives about 4.7 hours (an *extrapolation*, and probably an underestimate, because schoolbook's measured exponent is above 2), about 260× more. The effective rate (work of schoolbook divided by the time) reaches 539 "GFLOPS", against 2–4 for schoolbook.
- **Why schoolbook and the 4-way recursion stop at 2¹⁸.** One run of schoolbook at 2²⁰ would take about 17 minutes, and a measurement is a warm-up plus repetitions. This is stated in `POLY_SLOW_MAX`; the speed-up columns above therefore end at 2¹⁸.

#### 7.1.2 Matrices: n = 256 … 4096 measured again; n = 8192 not reached

| n | loops (ms) | 8-way (ms) | Strassen (ms) | loops / Strassen | 8-way / Strassen | 8-way / Strassen, session 1 |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 4.35 | 3.82 | 4.15 | 1.05 | 0.92 | 0.97 |
| 512 | 32.9 | 34.1 | 43.9 | 0.75 | **0.78** | 1.20 |
| 1024 | 851 | 464 | 240 | 3.55 | 1.93 | 1.12 |
| 2048 | 7054 | 2129 | 1629 | 4.33 | 1.31 | 1.76 |
| 4096 | 50 440 | 24 817 | 13 559 | 3.72 | 1.83 | 2.34 |

- **Strassen wins from n = 1024 in both sessions, by 1.1–1.9× at 1024–2048 and 1.8–2.3× at 4096.** At 512 and below it does not win (session 2: 0.78, i.e. Strassen *slower*; session 1: 1.20; both are in the "no gain" regime). The sentence "from n ≈ 1024–2048" of the conclusions stands; the single numbers 1.76× and 2.34× of session 1 are the upper ends of a range.
- **The matrix timings are much less repeatable than the polynomial ones.** The same configuration differs between the sessions by up to **76%** (8-way at n = 1024: 264 → 464 ms), by 43% (loops at 2048) and by 44% (Strassen at 512). Strassen is the most stable (≤ 14% from 1024 up). The likely cause is the cache and memory behaviour of WSL2 and the page placement of the 128 MiB matrices (not measured; there are no cache counters in this experiment). Consequence: all matrix ratios in this README are good to a factor of about 1.5, and the claim "Strassen is X times faster" should be quoted as a range.
- **n = 8192 was attempted and dropped.** Three matrices of 8192² doubles are 1.5 GB, and Strassen adds about 1.5 GB of buffers: 3.1 GB of the 3.8 GB that WSL2 has on this machine, so it fits. But one run of the standard loops at 8192 takes about 7 minutes (8 × the 50 s of n = 4096) and the program does a warm-up plus the repetitions; a first attempt had been running for 23 minutes inside that one variant when it was stopped. Running only Strassen at 8192 would have no baseline. Left as an open item (section 9).
- **Exponents** (the four sizes 512 … 4096): loops 3.48, 8-way 3.07, Strassen **2.76** (theory 2.81); with the three largest sizes only: 2.95, 2.87, 2.91. Four or three points with noise of this size do not determine an exponent better than about ±0.3 for matrices; the polynomial exponents (Karatsuba 1.58, 4-way 2.02, schoolbook 2.19 over 2¹⁴ … 2¹⁸) are the reliable evidence for the theory, the matrix exponents are consistent with it.

### 7.2 How the results are checked

A result at n = 4 194 304 cannot be checked against schoolbook (hours) or against the loops (hours at n = 8192). So each problem gets a reference that is **independent of the algorithms and cheap**, program [`verify.cpp`](verify.cpp) with the tools in [`reference.hpp`](reference.hpp), run by the `verify` check. Nothing in it is timed.

**Polynomials: every coefficient, exactly.**

1. *Independent exact product by the number-theoretic transform (NTT)*, O(n log n): the two polynomials are multiplied modulo two primes (998 244 353 and 469 762 049, both with a root of unity of order 2²³ or more) and each coefficient is rebuilt exactly with the Chinese remainder theorem (valid while |coefficient| ≤ 2.3·10¹⁷). It shares no code with schoolbook, the 4-way recursion or Karatsuba. The result of the algorithm is compared with it **coefficient by coefficient** (`vs_ntt_mismatches`, must be 0). This is a far stronger test than the first session's two evaluation points.
2. *The reference is itself tested*: for n ≤ 16 384 the algorithm's result is also compared with schoolbook (`vs_schoolbook_mismatches`, −1 = not run), and the unit tests compare the NTT with schoolbook on all lengths 1 … 70 and on larger ones (section 4).
3. *Evaluation modulo the Mersenne prime 2⁶¹ − 1* at six points (x = 1, x = −1 and four random ones): `(ab)(x) = a(x)·b(x)`. For two different polynomials of degree d the identity holds at a random x with probability at most d / (2⁶¹ − 1), about 2·10⁻¹² for d = 2²² (Schwartz–Zippel); the first session used the prime 10⁹ + 7, whose bound at that size is 4·10⁻³ per point.
4. *Overflow guard*: the coefficients are `int64`, and signed overflow would silently give a wrong result. Before multiplying, the program computes the worst case of any intermediate value (`overflow_bound`) and **refuses to run** (exit status 2) if it does not fit in `int64`. After d levels of Karatsuba the operands are sums of up to 2ᵈ coefficients, so they are at most 2ᵈB (B = largest input coefficient); their product has at most n/2ᵈ terms per coefficient, each at most (2ᵈB)², i.e. at most n·B²·2ᵈ; the recombination `z₁ = (a₀+a₁)(b₀+b₁) − z₀ − z₂` adds a factor below 4. So the bound is 4·n·B²·2ᵈ with d = the number of halvings until the length is ≤ the cutoff. For the plain algorithms it is n·B².

**Matrices: rounding error, and exactness on integers.**

1. *Rounding error against a finer reference.* A and B uniform in [−1, 1]. Rows of C (all rows for n ≤ 512, otherwise 16 random rows) are recomputed in `long double` (64-bit mantissa on x86-64 GCC / Clang, 2¹¹ times finer than `double`; `reference.hpp` refuses to compile where it is not finer, for example on MSVC) in the same summation order. `max_abs_err` and `rms_err` are the largest and the root-mean-square deviation on those rows. For n > 512 the maximum is therefore over 16 rows, a *lower bound* of the true maximum over all n² entries.
2. *Rigorous bounds* with u = 2⁻⁵³ and |a|, |b| ≤ 1: for the standard algorithm and the 8-way recursion (both add the n products of an entry in the same order) `|error| ≤ γₙ·n`, `γₙ = n·u/(1 − n·u)`, about n²·u. For Strassen, Higham (*Accuracy and Stability of Numerical Algorithms*, 2nd ed., Theorem 23.2): `|error| ≤ [(p/n₀)^(log₂12)·(n₀² + 5n₀) − 5p]·u` for matrices padded to p with the conventional algorithm on blocks of n₀; it grows like n^3.585. `err_over_bound` must be ≤ 1. The bounds are worst cases and very loose (below); the check proves the error never *exceeds* them, and `err_over_nu` = `max_abs_err / (n·u)` gives the error in the natural unit.
3. *Exactness on integers.* With entries in {−3, …, 3} every product and sum is an integer far below 2⁵³, so the algorithms must give the **exact** result. All n² entries are tested with Freivalds' test (`C·r = A·(B·r)`, compared exactly) for 20 random 0/1 vectors r; a wrong entry survives one vector with probability ≤ ½, all of them with ≤ 2⁻²⁰. This checks the whole matrix, including Strassen's padding for n = 100, 255 and 1000 (not powers of two).

### 7.3 Result: polynomials (42 runs, all passed)

All three algorithms at n = 100 … 131 072 (schoolbook and the 4-way recursion up to there) and Karatsuba up to 2²², with coefficient ranges B = 100 and B = 1000 (so products with larger numbers too): **0 mismatching coefficients against the NTT product in every run; 6 of 6 evaluation points correct in every run; 0 mismatches against schoolbook wherever it was run (n ≤ 16 384).** Table: [`poly-verification.csv`](results/2026-12-09-ryzen5500u-wsl2-large/poly-verification.csv). Karatsuba, cutoff 32:

| n | B | largest coefficient found | worst-case bound (4·n·B²·2ᵈ) | int64 limit 9.2·10¹⁸ |
| ---: | ---: | ---: | ---: | --- |
| 2¹⁶ | 100 | 3.4·10⁶ | 5.4·10¹² | far below |
| 2¹⁶ | 1000 | 3.4·10⁸ | 5.4·10¹⁴ | far below |
| 2²⁰ | 100 | 1.5·10⁷ | 1.4·10¹⁵ | below |
| 2²⁰ | 1000 | 1.5·10⁹ | 1.4·10¹⁷ | below |
| 2²² | 100 | 3.4·10⁷ | 2.2·10¹⁶ | below |
| 2²² | 1000 | 3.4·10⁹ | **2.2·10¹⁸** | below, within a factor 4 |
| 2²² | 10 000 | – | 2.2·10²⁰ | **refused** (exit status 2) |

- The **worst-case bound is very pessimistic**: the largest coefficient actually found is 10⁶ … 10⁹ times smaller (random signs cancel). It is the bound that is *guaranteed*, which is why the program refuses B = 10 000 at 2²² although the real values (about 3·10¹¹) would fit. For the integer range of the first session (B = 100) the margin to the int64 limit is more than 400×; B = 1000 at 2²² is the largest power-of-ten range that the guarantee covers. Larger numbers would need `__int128`, modular arithmetic with CRT, or a big-integer type (not implemented).
- The NTT reference needs the true coefficients below 2.3·10¹⁷ (n·B² ≤ 4.2·10¹² here) and a product of at most 2²³ coefficients, which bounds the n that can be verified (2²² here).

### 7.4 Result: matrices (27 runs, all passed)

Accuracy (cutoff 64; `max_abs_err`, in units of 10⁻¹³; the 8-way recursion has **exactly** the same error as the loops at every size, because it adds in the same order). Table: [`matrix-accuracy.csv`](results/2026-12-09-ryzen5500u-wsl2-large/matrix-accuracy.csv).

| n | loops = 8-way | Strassen | Strassen / loops | Strassen in units of n·u | Strassen error / worst-case bound |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 100 | 0.064 | 0.12 | 1.8 | 1.1 | 3·10⁻³ |
| 256 | 0.24 | 0.44 | 1.8 | 1.6 | 6·10⁻⁴ |
| 512 | 0.62 | 1.37 | 2.2 | 2.4 | 1.6·10⁻⁴ |
| 1024 | 0.83 | 3.84 | 4.6 | 3.4 | 4·10⁻⁵ |
| 2048 | 2.37 | 12.7 | 5.4 | 5.6 | 1·10⁻⁵ |
| 4096 | 4.27 | 47.7 | **11.2** | **10.5** | 3·10⁻⁶ |

![rounding error](../../docs/03-recursive-algorithms/figures/2026-12-09-ryzen5500u-wsl2-large/accuracy.png)

- **The loops and the 8-way recursion** have an error of about 0.6–1.1 n·u, growing roughly like n¹·⁰ (largest error 4.3·10⁻¹³ at n = 4096 for entries of size about 87). Their worst-case bound (n²·u) is 2·10⁻⁹ there, 4 000 times larger.
- **Strassen is less accurate, and the loss grows with n**: 1.8× the error of the loops at n = 256, **11×** at n = 4096 (4.8·10⁻¹², still a relative error of 5·10⁻¹⁴ against entries of size 87). The error grows roughly like n¹·⁷ (from n = 256 to 4096, 108×), against n¹·⁰ for the loops. Higham's worst-case bound grows like n³·⁶ and is 1.5·10⁻⁶ at n = 4096, about 300 000 times larger than the measured error. Both bounds hold in every run.
- **Deeper recursion costs accuracy** (Strassen at n = 2048, error against the base block size; the loops have 2.4·10⁻¹³):

  | cutoff | recursion levels | largest error | in units of n·u |
  | ---: | ---: | ---: | ---: |
  | 256 | 3 | 4.7·10⁻¹³ | 2.1 |
  | 64 | 5 | 1.3·10⁻¹² | 5.6 |
  | 16 | 7 | 4.1·10⁻¹² | 17.9 |
  | 4 | 9 | 1.8·10⁻¹¹ | 81.1 |

  Each level costs a factor of about 1.6–2.1 in error. So the cutoff that is fastest (32, section 6.4) is also less accurate than a larger one: speed and accuracy pull in opposite directions, and an application that needs accuracy should stop the recursion earlier.
- **Exactness: 20 of 20 Freivalds vectors exact in every run**, for all three algorithms and all sizes (also the non-powers of two 100, 255, 1000 where Strassen pads with zeros, and every cutoff of the table above).

**What is not covered.** n = 8192 for the matrices (section 7.1.2); the rounding-error figures at n > 512 come from 16 random rows; random data in [−1, 1] only (an adversarial matrix can make Strassen's error larger; Higham's bound is the guarantee); one random seed; the verification has no timing and runs on the same code the benchmark uses (a compiler problem would not be caught by an independent *implementation* but is caught by the independent *reference*).

## 8. Conclusions

1. **Both savings are real and match the theory.** Karatsuba: exponent 1.58 measured in both sessions (theory 1.585), now over 2¹⁵ … 2¹⁸ and over 2¹⁹ … 2²². Strassen: 2.86 (session 1) and 2.76 (session 2) measured (theory 2.807). The 4-way polynomial recursion and the 8-way matrix recursion do *not* save arithmetic, and the data agrees (exponent 2.0; same time as schoolbook up to the cache effect).
2. **The saving needs a large enough problem.** Karatsuba pays off from ~64 coefficients; Strassen only from n ≈ 1024 on this machine, because its 18 block additions and extra memory traffic cost more than one saved product on small blocks (at n = 512 it was 0.78× and 1.20× in the two sessions: no gain).
3. **The cutoff matters** and is different per algorithm (fast versions: smaller). A fair comparison needs the same base case for both recursions (done here) and a sweep (6.4).
4. **At the largest sizes:** Strassen 3.1–3.7× faster than the loops and 1.8–2.3× faster than the 8-way recursion at n = 4096 (13.6 s / 11.9 s against 50.4 s / 37.4 s, two sessions); Karatsuba 40–42× faster than the 4-way recursion at 262 144 coefficients (0.8 s against 31.7–33.4 s), and it multiplies 4.2 million coefficients in 65 s.
5. **Recursion alone helps the cache, not the arithmetic.** The 8-way and 4-way recursions are as fast as or faster than the plain loops once the data is larger than the L3, with no cache size in the code.
6. **The results are right at the large sizes** (section 7): every coefficient of every polynomial product equals an independent exact reference up to 2²² coefficients and coefficient ranges 100 and 1000, with no int64 overflow possible; every matrix product is exact on integer matrices up to n = 4096.
7. **Strassen pays for its speed with accuracy:** its rounding error is 1.8× that of the loops at n = 256 and 11× at n = 4096 and grows by a factor of about 1.6–2.1 per recursion level; it stays far below the theoretical worst case. The 8-way recursion has the same error as the loops.

## 9. Limits and open questions

- One machine, one thread, WSL2, medians of 3–7 runs, no error bars. No cache counters for this experiment yet (WSL2 counters are noisy; the `cache_counters` check could be enabled for n ≥ 512).
- **Matrix timings are not repeatable to better than about ±50% between sessions** (7.1.2); only two sessions exist, so the cause (WSL2 memory behaviour, page placement) is not established. Repeating the matrix timings on native Linux, or at least a third session, would show whether the 8-way and loops numbers or the Strassen ratios settle.
- **n = 8192 for the matrices was not measured** (about 7 minutes per run of the standard loops; Strassen at that size needs about 3.1 GB). It would add a fifth point to the matrix exponent fit and show whether Strassen's lead over the 8-way recursion keeps growing. Suggested: run it on a machine with more memory, with 1–2 repetitions.
- The cutoff sweep (6.4) was not repeated at the larger sizes; whether the best cutoff (32 for Strassen) stays the same at n = 4096 is untested.
- The rounding error at n > 512 is measured on 16 random rows, with random data in [−1, 1] and one seed (7.4). Strassen's memory use was not measured (≈ 9 blocks of `(n/2)²` doubles per level, so the whole recursion needs about 1.5 n² doubles on top of A, B, C).
- **Larger numbers** are only covered up to coefficient ranges 1000 at 2²² coefficients (the int64 guarantee, 7.3). Multiplying integers with many digits (a polynomial in base 10ᵏ plus carry propagation, Karatsuba's original use) or coefficients beyond int64 would need a big-integer or modular implementation; not done.
- `mm_naive` (textbook i, j, k loops) is implemented and tested but not in the default variants; see experiment 01 for its cost.
- Not implemented: FFT-based polynomial multiplication as a *benchmarked algorithm* (`O(n log n)`; an NTT exists in `reference.hpp`, but only as the verification reference and without optimisation, so it is not timed), Toom-Cook, Winograd's Strassen variant with 15 additions, a Strassen that stops by memory size rather than block size, matrices that are not square.
- The exponent fit uses only three to four points and is influenced by cache regimes (6.3); the polynomial fits (four sizes over a factor 8 in n) are the reliable ones.

## 10. Reproduce

Run from the repository root, in WSL / Linux. Replace the folder name with a real one (do not type the angle brackets: bash treats `<` as a redirect).

```bash
# session 1: sizes up to n = 4096 / 2^18 coefficients, cutoff sweep (about 30 minutes)
bash scripts/run.sh experiments/03-recursive-algorithms environment timings poly_timings cutoff_sweep \
    --out experiments/03-recursive-algorithms/results/2026-12-01-ryzen5500u-wsl2

# session 2: larger polynomials, matrices again, and the verification of the results (about 75 minutes)
bash scripts/run.sh experiments/03-recursive-algorithms/benchmark-large.conf environment timings poly_timings verify \
    --out experiments/03-recursive-algorithms/results/2026-12-10-ryzen5500u-wsl2-large

# only the verification, with the smaller default sizes of benchmark.conf (a few minutes)
bash scripts/run.sh experiments/03-recursive-algorithms verify --out /tmp/verify

# unit tests (run.sh builds only the benchmark program, so build the tests first)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target recursive_tests recursive_verify --parallel
./build/experiments/03-recursive-algorithms/recursive_tests      # expect: 3529 checks, 0 failed (about 7 s)
SIZES="64 128 256" POLY_SIZES="256 1024" REPS=3 bash scripts/run.sh experiments/03-recursive-algorithms timings poly_timings --out /tmp/quick   # smoke test
```

```powershell
.\.venv\Scripts\python.exe scripts/plot/make_figures.py experiments/03-recursive-algorithms/results/2026-11-30-ryzen5500u-wsl2
.\.venv\Scripts\python.exe scripts/plot/make_figures.py experiments/03-recursive-algorithms/results/2026-12-09-ryzen5500u-wsl2-large
.\.venv\Scripts\python.exe scripts/plot/make_figures.py --diagrams --experiment 03-recursive-algorithms
```

Single runs: `./build/experiments/03-recursive-algorithms/recursive_algorithms mm_strassen 1024 5 32` (`<variant> <n> [repetitions] [cutoff]`; variants `mm_naive mm_loops mm_recursive mm_strassen poly_schoolbook poly_recursive poly_karatsuba`).

Single verifications (exit status 0 = passed, 1 = a check failed, 2 = invalid request, e.g. a possible int64 overflow):

```bash
./build/experiments/03-recursive-algorithms/recursive_verify poly poly_karatsuba 1048576 32 1000   # <variant> <n> [cutoff] [max_coefficient]
./build/experiments/03-recursive-algorithms/recursive_verify matrix mm_strassen 1024 16           # <variant> <n> [cutoff]
```

Each prints a CSV header and one row; the columns are explained in the header comment of [`verify.cpp`](verify.cpp).
