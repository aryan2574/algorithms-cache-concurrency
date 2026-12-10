# Interval-bound mergesort (trailing 1s)

Reading note for experiment 02, **before** coding or measuring a third variant.

Agenda: [../agenda.md](../agenda.md). Existing recursive vs classic bottom-up report: [../../experiments/02-merge-sort/README.md](../../experiments/02-merge-sort/README.md). Cache vocabulary: [../theory/caches.md](../theory/caches.md).

## 1. Why a third version?

Experiment 02 already compares two schedules that use the **same** `merge`:

| Version | How merges are ordered | Cache story |
| --- | --- | --- |
| `recursive` | depth-first: finish left half, finish right half, then merge them | once a subarray fits in cache, stay on it |
| `iterative` (classic bottom-up) | breadth-first: all width-2, then all width-4, then all width-8, … | every pass may reload the whole array |

The professor’s next idea: produce the **recursive** merge order with a **for-loop**, by emitting intervals `[a, b]` that say “merge the two sorted halves of this range now.”

Expected claim to test later:

- cache misses ≈ recursive (same merge order),
- wall time maybe better (no call / stack overhead).

This page only explains the schedule. Implementation and measurements come after you understand the intervals.

## 2. What `[a, b]` means

Indices are **inclusive**. The interval `[a, b]` is the range that becomes sorted by **one** merge step. Its two children (already sorted) are the left and right halves:

$$
[a,b] \quad\text{merges}\quad
\bigl[a,\; m\bigr]
\;\text{and}\;
\bigl[m+1,\; b\bigr]
\quad\text{where}\quad
m = \frac{a+b-1}{2}\quad\text{(for power-of-two lengths)}.
$$

Example: `[0, 7]` means merge `[0, 3]` with `[4, 7]`.

For length $2^i$, the midpoint is simply $a + 2^{i-1} - 1$, or in half-open code style `[lo, hi)` with `mid = (lo+hi)/2` — same geometry, different endpoint convention. The interval language here matches the professor’s wording.

## 3. Recursive merge order (the target)

For an array of length 8, top-down mergesort merges in this order:

```text
[0,1]
[2,3]
[0,3]
[4,5]
[6,7]
[4,7]
[0,7]
```

For `n = 16` the list continues with the same pattern shifted by 8, then glues the two halves together:

```text
[8,9] [10,11] [8,11] [12,13] [14,15] [12,15] [8,15] [0,15]
```

(the last four intervals all end at `b = 15`, which has four trailing 1s).

Tree view (post-order = the list above):

```text
                    [0,7]
                   /     \
              [0,3]       [4,7]
             /    \       /    \
         [0,1]  [2,3] [4,5]  [6,7]
```

Classic bottom-up does a **different** order (left-to-right at each width):

```text
[0,1] [2,3] [4,5] [6,7]     ← all width 2
[0,3] [4,7]                 ← all width 4
[0,7]                       ← width 8
```

Same merges, different time order → different cache reuse. The interval method must reproduce the **first** list, not the second.

## 4. The pattern in the right endpoint `b`

Look only at the completed intervals’ right ends:

| step | `[a, b]` | `b` in binary | trailing `1` bits |
| ---: | --- | --- | ---: |
| 1 | `[0, 1]` | `0001` | 1 |
| 2 | `[2, 3]` | `0011` | 2 |
| 3 | `[0, 3]` | `0011` | (same `b`) |
| 4 | `[4, 5]` | `0101` | 1 |
| 5 | `[6, 7]` | `0111` | 3 |
| 6 | `[4, 7]` | `0111` | (same `b`) |
| 7 | `[0, 7]` | `0111` | (same `b`) |
| 8 | `[8, 9]` | `1001` | 1 |

Rule:

1. Walk odd right endpoints $b = 1, 3, 5, 7, 9, \ldots$ (as long as $b < n$).
2. Let $k =$ number of **trailing ones** in the binary representation of $b$.
3. Emit **$k$** merges that all end at this $b$, from small to large:

$$
\text{for } i = 1, 2, \ldots, k:\qquad
[a,b] = \bigl[b - 2^{i} + 1,\; b\bigr].
$$

Worked example for $b = 7$ (`0111`, $k = 3$):

| $i$ | length $2^i$ | $a = b - 2^i + 1$ | interval |
| ---: | ---: | ---: | --- |
| 1 | 2 | $7-2+1=6$ | `[6, 7]` |
| 2 | 4 | $7-4+1=4$ | `[4, 7]` |
| 3 | 8 | $7-8+1=0$ | `[0, 7]` |

That is exactly the recursive order for the right half and then the full array.

## 5. Pseudocode (emit intervals only)

Counting trailing ones: keep shifting right while the low bit is 1, or use a bit intrinsic (`std::countr_one` in C++20).

```text
# n = power of two for the clean picture
for b = 1, 3, 5, ..., n-1:          # odd right endpoints
    x = b
    i = 1
    while (x & 1) == 1:             # one merge per trailing 1
        length = 2^i
        a = b - length + 1
        emit [a, b]                 # merge left [a, mid] with right [mid+1, b]
        x = x >> 1
        i = i + 1
```

Turning this into mergesort: instead of `emit`, call the same `merge` you already use on the two halves of `[a, b]`. No recursion stack; the loop **is** the schedule.

Sketch with half-open indices (as in `experiments/02-merge-sort/main.cpp`):

```text
# inclusive [a,b]  →  half-open [a, b+1)
# mid inclusive   →  mid_excl = a + (b-a+1)/2
merge(A, a, mid_excl, b+1, temp)
```

## 6. Tiny walk-through for `n = 8`

```text
b=1 (0001)  → k=1  →  [0,1]
b=3 (0011)  → k=2  →  [2,3], [0,3]
b=5 (0101)  → k=1  →  [4,5]
b=7 (0111)  → k=3  →  [6,7], [4,7], [0,7]
```

Full emitted list:

```text
[0,1] [2,3] [0,3] [4,5] [6,7] [4,7] [0,7]
```

Matches section 3. Classic bottom-up would have done `[4,5]` and `[6,7]` **before** `[0,3]`; here `[0,3]` comes earlier — that is the locality difference.

## 7. How this sits next to what you already measured

```text
                    same merge routine
                           |
        +------------------+------------------+
        |                  |                  |
   recursive          classic iterative    interval / trailing-1s
   (call tree)        (width passes)       (for-loop over b)
        |                  |                  |
   depth-first         breadth-first       depth-first order
   merge order         merge order         without recursion
```

| | Recursive | Classic iterative | Interval (trailing 1s) |
| --- | --- | --- | --- |
| Merge order | depth-first | breadth-first | depth-first |
| Recursion | yes | no | no |
| Predicted cache misses | best of the three so far | worse for large $n$ | ≈ recursive |
| Predicted overhead | call / stack cost | none | none (loop + bit ops) |

Experiment 02 already showed: for large $n$ (past the L3), recursive beats classic iterative on time and L2 misses; for small $n$ the iterative version is slightly faster. The hypothesis for this third schedule was: **misses stay like recursive, time may improve** (result in section 9).

## 8. Edge cases (read before coding)

- **Power of two `n`.** The clean trailing-ones story matches a perfect binary tree. **Decision taken in the implementation: `n` must be a power of two**; the program refuses `interval` otherwise (exit status 1). For other lengths the rule would need clamped ends (like the iterative code's `min(...)`) and the order would no longer equal the recursive one exactly, because the recursive version splits at `lo + (hi - lo) / 2`, which is not a power-of-two boundary. Not done.
- **Inclusive vs half-open.** Docs here use inclusive `[a,b]`; the C++ experiment uses half-open `[lo, hi)`. Convert carefully once, in one place.
- **Not funnelsort.** This still does classic binary merges. It only changes **when** each merge runs. I/O-optimal cache-oblivious sorting is a separate topic (already in the experiment 02 literature section).

## 9. Implementation in this repo

Variant name: **`interval`** in [`experiments/02-merge-sort/main.cpp`](../../experiments/02-merge-sort/main.cpp).

Core loop (half-open indices, `n` a power of 2):

```cpp
for (std::size_t b = 1; b < n; b += 2) {
    const int trailing_ones = std::countr_one(b);
    for (int i = 1; i <= trailing_ones; ++i) {
        const std::size_t length = std::size_t{1} << i; // 2^i
        const std::size_t a = b + 1 - length;
        const std::size_t mid = a + length / 2;
        const std::size_t hi = a + length;              // == b + 1
        merge(A, a, mid, hi, temp);
    }
}
```

Inclusive `[a, b]` from the professor maps to half-open `[a, b+1)` here — same merges as recursive.

Run one size:

```bash
./build/experiments/02-merge-sort/merge_sort interval 65536
```

Full comparison (WSL / Linux):

```bash
bash scripts/run.sh experiments/02-merge-sort environment timings cache_counters \
  --out experiments/02-merge-sort/results/$(date +%F)-ryzen5500u-wsl2-interval
```

### Measured (2026-12-09, WSL2)

Session: `experiments/02-merge-sort/results/2026-12-09-ryzen5500u-wsl2-interval/`.

- **L2 misses:** interval has the same order as recursive and is slightly *lower* (0.61×, 0.90×, 0.78×, 0.84× of recursive at $n=2^{16}, 2^{18}, 2^{20}, 2^{22}$), both much better than classic iterative (at $n=2^{22}$: 0.99M / 1.18M / 3.36M). The hypothesis on cache behaviour **holds**. Why interval is consistently a little lower is not established: each counter row is the mean of 5 runs on WSL2, and the recursion's stack traffic is a possible but untested explanation (interval does execute 11–16% fewer L1 loads than recursive, see the experiment README 5.3, which fits that, but L1 loads are not L2 misses). Do not claim more than "equal or slightly better".
- **Wall-clock:** noisier in this WSL pass; do not lean on a single timing session for “interval is always faster.” Interval was *slower* than recursive at $n=2^{10}$ (+54%) and $2^{18}$ (+45%), faster at $2^{20}$ (102 vs 157 ms, but recursive looks anomalously slow there compared with the 2026-11-15 sessions), and equal within 2% at $2^{22}$. The claim supported by the data is the matching miss profile, not a speed-up.

Figures: `docs/02-merge-sort/figures/2026-12-09-ryzen5500u-wsl2-interval/`.

### Tests

[`experiments/02-merge-sort/tests.cpp`](../../experiments/02-merge-sort/tests.cpp) (target `merge_sort_tests`, 4818 checks, run time under a second) includes `main.cpp` with `main` renamed, so it tests the real sorts:

1. all three versions equal `std::sort` for every power of two from 1 to $2^{15}$ and eight input patterns (random, sorted, reverse, all equal, 4 distinct values, sawtooth, organ pipe, `int64` extremes), also when the scratch buffer holds stale data from an earlier sort;
2. the classic iterative version also sorts every length 1 … 300;
3. the trailing-ones rule of section 4, written independently of the code (trailing ones counted by shifting), produces exactly the merge list of the recursive algorithm, in the same order, for every power of two up to $2^{12}$, starts with the list of section 6 for $n = 8$, and `std::countr_one` agrees with the hand count for every odd `b`.

Check that the test can fail: changing `i <= trailing_ones` to `i < trailing_ones` in a copy of the loop makes 88 of the checks fail. **What it does not prove:** that the code emits the merges *in that order* is not observed directly (the loop calls `merge` internally and the sorted result does not depend on the order of independent merges); it follows from the code matching the rule, which is a three-line loop that can be read against section 5, and is supported by the miss counts above.

Run: `cmake --build build --target merge_sort_tests && ./build/experiments/02-merge-sort/merge_sort_tests`.
