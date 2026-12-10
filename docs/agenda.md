# Agenda

Reading order for the thesis work: this page → [findings](findings.md) → the experiment report → [cache theory](theory/caches.md) when you need the hardware vocabulary.

For the **new** mergesort follow-up (interval bounds / trailing 1s), read [02-merge-sort/interval-bounds.md](02-merge-sort/interval-bounds.md) **before** changing experiment 02 code or running new measurements.

## Thesis question

How much do memory layout and access order cost in classical algorithms, and can cache-aware and cache-oblivious designs fix it when the data no longer fits in the CPU caches?

## Experiments

| # | Experiment | Status | Report |
| --- | --- | --- | --- |
| 01 | Matrix multiplication + transposition: access order, layouts, cache-aware vs cache-oblivious | **done** (multiply 2026-10-13 … 2026-11-15; transpose measured 2026-11-15) | [README](../experiments/01-matrix-multiplication/README.md) |
| 02 | Merge sort and the cache | **done** (measured twice 2026-11-15; tasks 5–10); **follow-up open** — interval / trailing-1s schedule | [README](../experiments/02-merge-sort/README.md) · [interval bounds](02-merge-sort/interval-bounds.md) |
| 03 | Recursive matrix multiplication (8-way, Strassen) and polynomial multiplication (schoolbook, 4-way, Karatsuba) | **done** (measured 2026-11-30; larger sizes + verification of the results 2026-12-09) | [README](../experiments/03-recursive-algorithms/README.md) |

## Timeline

| Date | Professor's task (exact wording) | Status |
| --- | --- | --- |
| 2026-10-13 | "For 2D matrix, the caching are row wise but when we move along the column, we are breaking the caching and check if this could be improved." | done — `naive` vs `row_wise` vs `tiled`, first timings and counters (2026-10-18) |
| 2026-11-01 | (1) Theoretical derivation of cache misses for (a) row-major × row-major (`naive`), (b) row-major × col-major (`row_wise`), (c) tiled. (2) Lower bound for the number of cache misses in matrix multiplication. (3) Three regimes: whole matrix < cache; single row < cache < whole matrix; cache < single row — how do the algorithms perform? (4) Understand the nature of the computer's cache hierarchy; which cache are we measuring? | done — formulas, lower bound, regimes, L2 (not LLC) counters, power-of-two conflict, L3 sweep |
| 2026-11-14 | (1) Cache oblivious for all three matrix types → row major, column major, tile wise. (2) Cache aware matrix multiplication, and compare the results. (3) Different tile sizes; what if the whole matrix / the tile does not fit; cases "whole matrix > cache > single row" and "single row > cache". | done for n ≤ 2048; "single row > cache" only partial (n = 4096 stopped for wall time) |
| 2026-11-15 | (figures for the report; finish counters) | figures done; multi-layout counter run started and stopped |
| 2026-11-15 | Exact wording: "The paper about cache oblivious algorithms studies a simpler problem: matrix transposition. That is, from matrix A compute A^T. This is trivial to do with two nested for-loops but apparently a recursive algorithm has better cache behavior, and you'll be able to test it on much bigger matrices since transposition costs O(n^2) whereas matrix multiplication costs O(n^3), at least if we apply a version of the ‘high-school matrix multiplication algorithm’, which we do." | **done** — timings n=1024…8192 + perf counters n=1024…4096; recursive up to **6.0×** faster / **5–10×** fewer L2 misses; also `transposed_b` / `tiled_transposed_b` |
| 2026-11-15 | Merge sort tasks 5–10: (5) recursive mergesort with iterative merge; (6) unroll to iterative bottom-up (powers of 2); (7) which is faster — recursion overhead vs cache locality; (8) measure both vs `n`, how the discrepancy changes; (9) theoretical cache misses for recursive and iterative; (10) literature on cache behaviour of mergesort and sorting lower bounds. | **done** — two sessions; recursive wins past L3 (**~1.2×** at n=2²²; **~2.5–5×** fewer L2 misses); lit: Aggarwal–Vitter, Frigo et al., funnelsort / tall cache, LaMarca & Ladner |
| 2026-12-09 | Exact wording (paraphrase kept close): In merge sort with recursion we divide the array into parts; if we can find lower and upper bounds and sort/merge accordingly, we can merge effectively. Write code that produces interval bounds `[a,b]` in a for-loop — `[a,b]` indicates which range should now be merged (e.g. `[0,7]` means merge `[0,3]` and `[4,7]`). The recursive algorithm does `[0,1]`, `[2,3]`, `[0,3]`, `[4,5]`, `[6,7]`, `[4,7]`, `[0,7]`, `[8,9]`, … Keep track of the “trailing 1s” in `b`, then write mergesort without recursion. Cache misses should match the recursive function; maybe faster from reduced overhead. | **done** — variant `interval`; session `…-wsl2-interval/`; L2 misses same order as recursive, 0.6–0.9× of it (and ≪ iterative); tests in `merge_sort_tests`; wall-clock noisier under WSL — see findings |
| 2026-11-30 | Implement matrix multiplication recursively, and polynomial multiplication (e.g. `3x⁰ + 4x + 6x² + 2x³`), with all tests and results as graphs. Compared: standard vs recursive vs Strassen; schoolbook vs recursive vs Karatsuba. (Paraphrased; the exact wording of the professor was not recorded.) | **done** — Strassen **2.3×** faster than the 8-way recursion and **3.1×** faster than loops at n = 4096; Karatsuba **39×** faster than the 4-way recursion at 2¹⁸ coefficients; measured exponents 2.86 (theory 2.81) and 1.58 (theory 1.585); 2274 unit-test checks pass |
| 2026-12-09 | For experiment 03: "go for higher numbers and calculations and check the results". (Paraphrased from the student's report of the professor's request; the exact wording was not recorded. Interpreted as larger sizes + checking that the results are right.) | **done, with limits** — polynomials to **2²² coefficients** (Karatsuba 65 s, 3.0× per doubling, exponent 1.58) and matrices re-measured to n = 4096; results verified against an independent exact NTT product (42 runs, 0 wrong coefficients, int64 overflow excluded for coefficients up to 1000) and matrices for rounding error and exactness (27 runs): **Strassen's error is 1.8× the loops' at n = 256 and 11× at n = 4096**. Not reached: matrices n = 8192 (about 7 min per run of the standard loops). 3529 unit-test checks pass |

Day-by-day notes (lab notebook) live under each experiment's `notes/` folder.

## Open items

- Finish or drop the multi-layout multiply cache-counter run (experiment 01).
- Optional (interval mergesort): repeat timings on a quieter machine / native Linux; wall-clock in the 2026-12-09 WSL session was noisier than the L2 counters.
- Optional (merge sort): larger n / native Linux L3 counters; funnelsort for the optimal bound.
- Experiment 03 (optional): FFT polynomial multiplication as a benchmarked algorithm (O(n log n); an NTT already exists as the verification reference); cache counters for Strassen / Karatsuba; confirm with the professor whether "graph" meant charts (done) or graphs as adjacency matrices (path counting, transitive closure).
- Experiment 03: **confirm with the professor what "higher numbers" meant** — larger sizes (done) and larger coefficient values (done up to 1000 at 2²² coefficients with an int64 guarantee) or multiplying big integers with many digits (not done). Also open: matrices n = 8192 (needs a bigger / faster machine), cutoff sweep at n = 4096, a third matrix session (the matrix timings differ by up to 76% between the two sessions).
- Optional later: n = 4096 for tile-wise / oblivious multiply, Z-order layout, native Linux L3 counters, error bars.
