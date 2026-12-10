# Findings

Half a page per experiment. Full tables, figures and method: the experiment's own README. Agenda and professor tasks: [agenda.md](agenda.md).

---

## 01 — Matrix multiplication

**Report:** [experiments/01-matrix-multiplication/README.md](../experiments/01-matrix-multiplication/README.md) · **Theory:** [theory/caches.md](theory/caches.md) · **Data:** `results/2026-10-18-…`, `2026-11-01-…`, `2026-11-14-…-run2/`

**Question.** How much does column-wise vs row-wise access cost in `C = A * B`, and can tiling (cache-aware) and recursion (cache-oblivious) fix it when the data leaves the cache? Three storage layouts: row-major, column-major, tile-wise.

**Results.**

- **Access order.** `row_wise` is 2.4–3.4× faster than `naive` at ordinary sizes, and **9–24×** at powers of two (n = 256 / 512 / 1024) because a whole column of B then maps to 1–2 L1 sets. Without SIMD at n = 500 the gap is still **2.3×**; vectorisation adds about 1.2×.
- **Counters match the formulas.** `row_wise` L1 misses = `n³/8` within 1–7%. `naive` ≈ `n³` once the column does not fit or collides. On this CPU `perf` `cache-misses` counts **L2** misses, not last-level.
- **Tiling.** No gain up to n = 512. From ~n = 600 (B leaves usable L3) `tiled` is **1.3–2.4×** faster than `row_wise`. Best tile at n = 1024 / 2048 is **T = 128** (U-shaped curve); T = 4 is up to 5.3× *slower* than no tiling. A tile larger than L3 (T = 512) can be worse than plain loops on row-major.
- **Layouts and oblivious.** Cache-oblivious matches tuned cache-aware within ~7% (noise) on every layout, with no tile size to choose. Fastest at n = 2048: **oblivious + tile-wise**, 1819 ms vs 4905 ms for `row_wise` (**2.7×**). Column-major mirrors row-major for plain loops (within 2%).
- **Regimes.** (a) and (b) shown at every cache level. (c) "cache < single row" on L1 needs n > 4096 — only partly measured at n = 4096; expected extra slowdown of `row_wise` **not** seen.

**Limits.** WSL2: noisy counters, no L3/DRAM events. Why tile-wise wins stays a hypothesis (counter run stopped). One machine, one thread, `double`, medians only. Differences under ~10% unreliable.

**Transposition** (`…-transpose/`, counters `…-transpose-counters/`). Out-of-place `B = Aᵀ`. Recursive (base 16) is **3.1–6.0×** faster than nested loops; **5–10×** fewer L2 misses (perf `cache-misses` on Zen 2). L1 *rate* alone is misleading; absolute L2 misses match the timings. Counters stop at n = 4096 (**CPU-time limit** of this laptop under `perf`; n = 8192 timings exist). Figures: `transpose_vs_n`, `transpose_cache_misses`.

**Multiply with B transposed** (`…-transposed-b/`). Versions `transposed_b` / `tiled_transposed_b` (A row-major, B stored as Bᵀ, loops ijk ± tiling) — professor case b literally. Beats `naive` a lot; loses to `row_wise` / `tiled` (same traffic idea, better loop shape). At n = 2048 tiled-on-Bᵀ is within ~5% of `tiled` (both at T = 32). Absolute milliseconds in that session are higher than the 2026-11-14 sweep; use ratios inside the session. `naive` at n = 2048 skipped: **CPU-time limit** (O(n³) on Ryzen 5 5500U). Figure: `transposed_b_vs_row_wise`.

### Corrected since October

| Old claim | Correction |
| --- | --- |
| `cache-misses` = last-level / LLC | **L2** misses on Zen 2 |
| "10–25× for n ≥ 256" | only at **powers of two**; nearby sizes ~3× |
| "14× without SIMD is the memory effect" | true at n = 512 (conflicts); **2.3×** at n = 500 |
| "hardware counts only demand misses" | L2 event yes; **L1 includes prefetch** |
| "counters do not explain tiled at n = 1024" | L1 counters *should not*; win is L3/RAM reuse (GFLOPS sweep) |
| "best tile T = 128" as general | power-of-two sizes; at n = 1000 best was **d = 32** (~10% gap, near noise) |

---

## 02 — Merge sort

**Complete** for recursive vs classic bottom-up (two sessions, 2026-11-15, Ryzen 5 5500U / WSL2). Report: [experiments/02-merge-sort/README.md](../experiments/02-merge-sort/README.md).

Recursive vs iterative, same `merge`, `int64`, powers of two. **Iterative slightly faster while data fits in L3**; **recursive faster from the L3 boundary** (~**1.10–1.22×**, both runs). L2 misses **~2.5–5×** higher for iterative at `n ≥ 2¹⁸` (small-n counters noisy under WSL2). Theory: recursive $O((n/L)(1+\log_2(n/Z)))$, iterative $\Theta((n/L)\log n)$; with the temp buffer counted the ratio is $\log_2 n / \log_2(2n/Z)$, about **3.1** on this L2 at $n = 2^{22}$, and the measured L2 ratio there is about **2.7**. Aggarwal–Vitter lower bound needs funnelsort. Figures: `docs/02-merge-sort/figures/2026-11-15-ryzen5500u-wsl2-run2/`.

**Follow-up (2026-12-09):** third schedule `interval` — trailing 1s in `b` emit the recursive merge order without recursion. Reading: [02-merge-sort/interval-bounds.md](02-merge-sort/interval-bounds.md). Session: `results/2026-12-09-ryzen5500u-wsl2-interval/`. **Cache hypothesis holds:** at $n=2^{22}$ L2 misses are 1.18M (recursive), **0.99M (interval)**, 3.36M (iterative) — interval has the same order as recursive (0.61–0.90× of its misses at every size, cause not established) and is ~3.4× better than classic iterative. The code was verified separately: `merge_sort_tests` (4818 checks) shows all versions sort like `std::sort` and that the trailing-ones rule reproduces the recursive merge order. L1 miss rate: recursive 2.9–3.6%, interval 2.8–4.5% (it does 11–16% fewer L1 loads with about the same number of L1 misses, so the rate is higher), iterative 5.9–6.7%. **Wall-clock is noisier** in this WSL session (at $n=2^{20}$ recursive looked oddly slow; at $n=2^{22}$ all three within ~2%); trust the counters more than one timing pass for the locality claim. Figures: `docs/02-merge-sort/figures/2026-12-09-ryzen5500u-wsl2-interval/`.

---

## 03 — Recursive matrix and polynomial multiplication

**Complete** (session 1 2026-11-30, session 2 with larger sizes and result verification 2026-12-09; Ryzen 5 5500U / WSL2). Report: [experiments/03-recursive-algorithms/README.md](../experiments/03-recursive-algorithms/README.md). Figures: `docs/03-recursive-algorithms/figures/2026-11-30-ryzen5500u-wsl2/` (`overview`, `speedup`, `normalised`, `exponents`, `cutoff_sweep`) and `…/2026-12-09-ryzen5500u-wsl2-large/` (the same plus `accuracy`).

Matrices: standard loops, 8-way recursion ($O(n^3)$), Strassen (7 products, $O(n^{2.807})$). Polynomials: schoolbook, 4-way recursion ($O(n^2)$), Karatsuba (3 products, $O(n^{1.585})$). Same base-case loops for the plain and the fast recursion, so only the number of recursive calls differs. 3529 unit-test checks pass; every benchmark run also verifies its result.

**Session 2 (2026-12-09): larger sizes and "check the results".**
- **Larger.** Polynomials to **2²² = 4.2 million coefficients**: Karatsuba takes 65 s, the time grows by **3.0× per doubling** and the fitted exponent over 2¹⁹ … 2²² is **1.58** (theory 1.585), the same as over 2¹⁵ … 2¹⁸. Schoolbook / 4-way stop at 2¹⁸ (schoolbook at 2²² would take about 4.7 hours, extrapolated). Matrices were re-measured up to n = 4096; **n = 8192 was not reached** (about 7 minutes per run of the standard loops).
- **Matrix timings are less repeatable than thought:** between the two sessions the same configuration differs by up to 76% (8-way at n = 1024: 264 vs 464 ms). So Strassen's lead over the 8-way recursion is a range: not faster at n ≤ 512, **1.1–1.9× at 1024–2048, 1.8–2.3× at 4096**. Polynomial timings reproduce within about 10%.
- **Results are right.** Every coefficient of every polynomial product (42 runs, up to 2²² coefficients, coefficient ranges 100 and 1000) equals an independent exact product from the number-theoretic transform; the int64 overflow guard proves no intermediate value can overflow (a range of 10 000 at 2²² is refused). All matrix products are exactly right on integer matrices (27 runs, n up to 4096, also non-powers of two where Strassen pads).
- **Strassen costs accuracy:** largest rounding error 1.8× that of the standard loops at n = 256, **11× at n = 4096** (4.8·10⁻¹² against 4.3·10⁻¹³), growing 1.6–2.1× per recursion level (n = 2048: cutoff 256 → 4 gives 4.7·10⁻¹³ → 1.8·10⁻¹¹). Far below the theoretical worst case (3·10⁵ times smaller). The 8-way recursion has exactly the loops' error. The fastest cutoff (32) is therefore not the most accurate.

- **Exponents match the theory:** Karatsuba **1.58** (theory 1.585), 4-way recursion 2.00, Strassen **2.86** (theory 2.81). Loops and schoolbook measure above their theory (3.34, 2.32) because of memory effects.
- **Karatsuba** wins from ~64 coefficients; **4× at 1024, 22× at 65 536, 39.5× over the 4-way recursion at 2¹⁸** (0.8 s against 31.7 s; 78× against schoolbook, but schoolbook is memory-bound there).
- **Strassen** only wins from **n ≈ 1024–2048**: 1.76× over the 8-way recursion at n = 2048, **2.34×** at n = 4096 (11.9 s against 27.9 s); 3.15× over the loops. At n ≤ 512 it is within the ±10% noise.
- **Cutoff:** U-shaped, and the fast algorithms want a smaller one (Strassen 32, Karatsuba 16; plain recursions 64–128). Best-vs-best: Strassen 1.3–1.6×, Karatsuba 12.6–22.8×.
- **Caveat:** the loops spike at n = 1024 (power-of-two conflict misses, as in experiment 01), so "loops / Strassen" there is not Strassen's gain; compare Strassen with the 8-way recursion.

**Limits.** One machine, one thread, WSL2, medians of 3–7 runs, no cache counters, Strassen's memory not measured, no benchmarked FFT, no big-integer multiplication, matrices n = 8192 and the cutoff sweep at large n not done, rounding error at n > 512 measured on 16 rows.

