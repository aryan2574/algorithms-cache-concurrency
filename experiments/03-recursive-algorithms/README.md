# Experiment 03: Recursive matrix and polynomial multiplication

**Status:** done (measured 2026-11-30, Ryzen 5 5500U / WSL2). Short version: [docs/findings.md](../../docs/findings.md). What was asked and when: [docs/agenda.md](../../docs/agenda.md).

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

## 4. Tests

[`tests.cpp`](tests.cpp) (target `recursive_tests`, **2274 checks, all pass**):

- the worked polynomial example, `a·0`, `a·1`, `a·x` (shift), `(1+x)²`, `(1+x)³`, different lengths in both argument orders;
- every polynomial length 1 … 130 against schoolbook, with cutoffs 1, 2, 3, 8, 32 (exact equality); n = 3000 against schoolbook; n = 65536 by the identity `(ab)(x) = a(x)·b(x) mod p` at random points;
- known 2 × 2 product; identity and zero matrices (odd and even sizes); every matrix size 1 … 70 against the textbook i, j, k loops with cutoffs 1, 2, 4, 16, 64 (the 8-way recursion must match to 1e-12, Strassen to 1e-10); sizes 100, 128, 200, 256, 333; associativity `(AB)C = A(BC)` with Strassen.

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

Session `results/2026-11-30-ryzen5500u-wsl2`: `timings.csv` (matrices), `poly-timings.csv`, `cutoff-sweep.csv`, `environment.txt`.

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
- **Noise:** the same configuration measured twice differs by up to about 10% (n = 2048, 8-way: 2869 vs 2581 ms; schoolbook at n = 16384: 147 vs 118 ms in the sweep). Differences under about 10% are not interpreted.

## 7. Conclusions

1. **Both savings are real and match the theory.** Karatsuba: exponent 1.58 measured (theory 1.585). Strassen: 2.86 measured (theory 2.807). The 4-way polynomial recursion and the 8-way matrix recursion do *not* save arithmetic, and the data agrees (exponent 2.00; same time as schoolbook up to the cache effect).
2. **The saving needs a large enough problem.** Karatsuba pays off from ~64 coefficients; Strassen only from n ≈ 1024–2048 on this machine, because its 18 block additions and extra memory traffic cost more than one saved product on small blocks.
3. **The cutoff matters** and is different per algorithm (fast versions: smaller). A fair comparison needs the same base case for both recursions (done here) and a sweep (6.4).
4. **At the largest sizes:** Strassen 3.15× faster than the loops and 2.34× faster than the 8-way recursion at n = 4096 (11.9 s against 37.4 s); Karatsuba 39.5× faster than the 4-way recursion at 262 144 coefficients (0.8 s against 31.7 s).
5. **Recursion alone helps the cache, not the arithmetic.** The 8-way and 4-way recursions are as fast as or faster than the plain loops once the data is larger than the L3, with no cache size in the code.

## 8. Limits and open questions

- One machine, one thread, WSL2, medians of 5–7 runs, no error bars. No cache counters for this experiment yet (WSL2 counters are noisy; the `cache_counters` check could be enabled for n ≥ 512).
- Strassen's numerical error was not measured beyond the test tolerances (1e-9 relative on random data in [-1, 1]); its memory use was not measured (≈ 9 blocks of `(n/2)²` doubles per level).
- `mm_naive` (textbook i, j, k loops) is implemented and tested but not in the default variants; see experiment 01 for its cost.
- Not implemented: FFT-based polynomial multiplication (`O(n log n)`, the natural next step), Toom-Cook, Winograd's Strassen variant with 15 additions, a Strassen that stops by memory size rather than block size, matrices that are not square.
- The exponent fit uses only four points and is influenced by cache regimes (6.3).

## 9. Reproduce

Run from the repository root, in WSL / Linux. Replace the folder name with a real one (do not type the angle brackets: bash treats `<` as a redirect).

```bash
bash scripts/run.sh experiments/03-recursive-algorithms environment timings poly_timings cutoff_sweep \
    --out experiments/03-recursive-algorithms/results/2026-12-01-ryzen5500u-wsl2      # about 30 minutes

# unit tests (run.sh builds only the benchmark program, so build the tests first)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target recursive_tests --parallel
./build/experiments/03-recursive-algorithms/recursive_tests      # expect: 2274 checks, 0 failed
SIZES="64 128 256" POLY_SIZES="256 1024" REPS=3 bash scripts/run.sh experiments/03-recursive-algorithms timings poly_timings --out /tmp/quick   # smoke test
```

```powershell
.\.venv\Scripts\python.exe scripts/plot/make_figures.py experiments/03-recursive-algorithms/results/2026-11-30-ryzen5500u-wsl2
.\.venv\Scripts\python.exe scripts/plot/make_figures.py --diagrams --experiment 03-recursive-algorithms
```

Single runs: `./build/experiments/03-recursive-algorithms/recursive_algorithms mm_strassen 1024 5 32` (`<variant> <n> [repetitions] [cutoff]`; variants `mm_naive mm_loops mm_recursive mm_strassen poly_schoolbook poly_recursive poly_karatsuba`).
