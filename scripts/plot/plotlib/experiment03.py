"""Figures for experiment 03 (recursive matrix and polynomial multiplication).

Tables (columns as in experiment 01: n, algorithm, tile_size, repetitions, median_ms, gflops, checksum;
tile_size holds the recursion cutoff):
  timings        matrices:    mm_loops, mm_recursive, mm_strassen
  poly-timings   polynomials: poly_schoolbook, poly_recursive, poly_karatsuba
  cutoff-sweep   both problems, one row per (algorithm, size, cutoff)
  matrix-accuracy   rounding error against a long double reference (written by the `verify` check)
  poly-verification exact comparison of the polynomial results (`verify` check; shown as a table in
                    the README, not as a figure)

Colour = role of the algorithm, the same in every figure:
  grey dotted     the standard algorithm (loops / schoolbook)
  blue dashed     the plain divide and conquer (8-way / 4-way): same number of operations
  vermilion solid the fast divide and conquer (Strassen / Karatsuba): fewer recursive calls
"""

from __future__ import annotations

import math

import matplotlib.pyplot as plt
import matplotlib.ticker as mticker
import numpy as np

from . import style
from .data import NotApplicable, Run
from .experiment02 import _finish_layout, _plain_log_yaxis, _power_of_two_axis

# algorithm -> (matplotlib style, label, theoretical exponent)
ALGORITHMS = {
    "mm_loops": ({"color": style.GREY, "linestyle": ":", "marker": "x"}, "standard loops", 3.0),
    "mm_recursive": ({"color": style.BLUE, "linestyle": "--", "marker": "s"}, "recursive, 8 products", 3.0),
    "mm_strassen": ({"color": style.VERMILLION, "linestyle": "-", "marker": "o"}, "Strassen, 7 products",
                    math.log2(7)),
    "poly_schoolbook": ({"color": style.GREY, "linestyle": ":", "marker": "x"}, "schoolbook", 2.0),
    "poly_recursive": ({"color": style.BLUE, "linestyle": "--", "marker": "s"}, "recursive, 4 products", 2.0),
    "poly_karatsuba": ({"color": style.VERMILLION, "linestyle": "-", "marker": "o"}, "Karatsuba, 3 products",
                       math.log2(3)),
}
MATRIX = ["mm_loops", "mm_recursive", "mm_strassen"]
POLY = ["poly_schoolbook", "poly_recursive", "poly_karatsuba"]
# (slow reference, same-recursion reference, fast algorithm) for the speed-up figure
PROBLEMS = {
    "matrix": {"algs": MATRIX, "table": "timings", "xlabel": "matrix size n (n × n, double)",
               "title": "Matrix multiplication", "work": 3, "fast": "mm_strassen"},
    "poly": {"algs": POLY, "table": "poly-timings", "xlabel": "number of coefficients n (int64)",
             "title": "Polynomial multiplication", "work": 2, "fast": "poly_karatsuba"},
}


def _log_y(ax, fine: bool = False) -> None:
    """Log y axis with ticks at 1, 2, 5 per decade (more if `fine`) so a narrow range is readable."""
    subs = (1.0, 1.5, 2.0, 3.0, 4.0, 5.0, 7.0) if fine else (1.0, 2.0, 5.0)
    ax.set_yscale("log")
    ax.yaxis.set_major_locator(mticker.LogLocator(base=10, subs=subs, numticks=40))
    ax.yaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: f"{v:g}"))
    ax.yaxis.set_minor_locator(mticker.NullLocator())


def _exponent_label(label: str, theory: float) -> str:
    """'Strassen, 7 products' -> 'Strassen, 7 products   ~ n^2.81'."""
    return f"{label}   ~ n^{theory:g}" if theory == int(theory) else f"{label}   ~ n^{theory:.2f}"


def _series(df, algorithm: str):
    sub = df[df.algorithm == algorithm].sort_values("n")
    return sub.n.to_numpy(dtype=float), sub.median_ms.to_numpy(dtype=float)


def _fit_exponent(ns: np.ndarray, ts: np.ndarray, points: int = 4) -> float:
    """Slope of log(time) against log(n) over the `points` largest sizes."""
    ns, ts = ns[-points:], ts[-points:]
    return float(np.polyfit(np.log(ns), np.log(ts), 1)[0])


def _cache_marks(problem: str, run: Run) -> list[tuple[float, str]]:
    """n where the working set (three matrices / three arrays) passes the L2 and L3 size."""
    marks = []
    for name, size in run.machine.caches()[1:]:
        n = math.sqrt(size / 24) if problem == "matrix" else size / 32
        marks.append((n, f"3 operands > {name}"))
    return marks


def _draw_cache_marks(ax, marks, lo: float, hi: float) -> None:
    for x, label in marks:
        if lo <= x <= hi:
            ax.axvline(x, color="#888888", linestyle=":", linewidth=0.9, zorder=0)
            ax.text(x, 0.02, label, transform=ax.get_xaxis_transform(), rotation=90,
                    va="bottom", ha="right", fontsize=6, color="#555555")


def _tables(run: Run) -> list[str]:
    return [p for p, spec in PROBLEMS.items() if spec["table"] in run.tables]


def _need_some(run: Run) -> list[str]:
    problems = _tables(run)
    if not problems:
        raise NotApplicable("neither timings nor poly-timings in this folder")
    return problems


# ---------------------------------------------------------------------------- figures

def fig_overview(run: Run):
    """Time against n for the three algorithms of each problem, with the theoretical slopes."""
    problems = _need_some(run)
    fig, axes = plt.subplots(1, len(problems), figsize=(4.0 * len(problems) + 0.8, 3.9),
                             layout="constrained", squeeze=False)
    for ax, problem in zip(axes[0], problems):
        spec = PROBLEMS[problem]
        df = run.tables[spec["table"]]
        for alg in spec["algs"]:
            ns, ts = _series(df, alg)
            if len(ns) == 0:
                continue
            st, label, theory = ALGORITHMS[alg]
            ax.plot(ns, ts, label=_exponent_label(label, theory), **st)

        _power_of_two_axis(ax, sorted(df.n.unique()))
        _log_y(ax)
        _draw_cache_marks(ax, _cache_marks(problem, run), df.n.min(), df.n.max())
        ax.set_xlabel(spec["xlabel"])
        ax.set_ylabel("median time (ms)")
        ax.set_title(spec["title"])
        ax.legend(loc="upper left")
    _finish_layout(fig)
    return fig


def fig_speedup(run: Run):
    """Time of the slower algorithm divided by the time of the fast one (Strassen / Karatsuba)."""
    problems = _need_some(run)
    fig, axes = plt.subplots(1, len(problems), figsize=(4.0 * len(problems) + 0.8, 3.7),
                             layout="constrained", squeeze=False)
    for ax, problem in zip(axes[0], problems):
        spec = PROBLEMS[problem]
        df = run.tables[spec["table"]]
        fast_ns, fast_ts = _series(df, spec["fast"])
        if len(fast_ns) == 0:
            continue
        for alg in spec["algs"]:
            if alg == spec["fast"]:
                continue
            ns, ts = _series(df, alg)
            common = [n for n in fast_ns if n in set(ns)]
            ratio = [ts[list(ns).index(n)] / fast_ts[list(fast_ns).index(n)] for n in common]
            st, label, _ = ALGORITHMS[alg]
            ax.plot(common, ratio, label=f"{label} / {ALGORITHMS[spec['fast']][1].split(',')[0]}", **st)
            if ratio:
                ax.annotate(f"{ratio[-1]:.1f}×", (common[-1], ratio[-1]), textcoords="offset points",
                            xytext=(-4, 5), ha="right", fontsize=7, color=st["color"])
        ax.axhline(1.0, color=style.GREY, linestyle="--", linewidth=1.0)
        ax.axhspan(1.0 - style.NOISE_BAND, 1.0 + style.NOISE_BAND, color=style.GREY, alpha=0.15,
                   label="±10% noise band")
        _power_of_two_axis(ax, sorted(df.n.unique()))
        _log_y(ax, fine=(problem == "matrix"))
        ax.set_xlabel(spec["xlabel"])
        ax.set_ylabel(f"speed-up of {ALGORITHMS[spec['fast']][1].split(',')[0]}   (>1: it wins)")
        ax.set_title(f"{spec['title']}: speed-up")
        ax.legend(loc="upper left")
    _finish_layout(fig)
    return fig


def fig_normalised(run: Run):
    """Time divided by n^2 (polynomials) or n^3 (matrices): flat = that exponent, falling = better."""
    problems = _need_some(run)
    fig, axes = plt.subplots(1, len(problems), figsize=(4.0 * len(problems) + 0.8, 3.7),
                             layout="constrained", squeeze=False)
    for ax, problem in zip(axes[0], problems):
        spec = PROBLEMS[problem]
        df = run.tables[spec["table"]]
        p = spec["work"]
        for alg in spec["algs"]:
            ns, ts = _series(df, alg)
            if len(ns) == 0:
                continue
            st, label, _ = ALGORITHMS[alg]
            ax.plot(ns, ts / ns**p * 1e6, label=label, **st)  # nanoseconds per n^p
        _power_of_two_axis(ax, sorted(df.n.unique()))
        _log_y(ax, fine=(problem == "matrix"))
        ax.set_xlabel(spec["xlabel"])
        ax.set_ylabel(f"time / n^{p}   (ns)")
        ax.set_title(f"{spec['title']}: time per n^{p}")
        ax.legend(loc="best")
    _finish_layout(fig)
    return fig


def fig_exponents(run: Run):
    """Measured growth exponent (slope on log-log axes, largest four sizes) against the theory."""
    problems = _need_some(run)
    fig, axes = plt.subplots(1, len(problems), figsize=(3.8 * len(problems) + 0.8, 3.6),
                             layout="constrained", squeeze=False)
    for ax, problem in zip(axes[0], problems):
        spec = PROBLEMS[problem]
        df = run.tables[spec["table"]]
        xs, labels = [], []
        for i, alg in enumerate(spec["algs"]):
            ns, ts = _series(df, alg)
            if len(ns) < 3:
                continue
            st, label, theory = ALGORITHMS[alg]
            measured = _fit_exponent(ns, ts)
            ax.bar(i - 0.2, measured, width=0.38, color=st["color"], label="measured" if i == 0 else None)
            ax.bar(i + 0.2, theory, width=0.38, color="white", edgecolor=st["color"], hatch="///",
                   label="theory" if i == 0 else None)
            ax.text(i - 0.2, measured + 0.03, f"{measured:.2f}", ha="center", fontsize=7)
            ax.text(i + 0.2, theory + 0.03, f"{theory:.2f}", ha="center", fontsize=7)
            xs.append(i)
            labels.append(label.replace(", ", ",\n"))
        ax.set_xticks(xs)
        ax.set_xticklabels(labels, fontsize=7)
        ax.set_ylim(0, spec["work"] + 0.7)
        ax.set_ylabel("growth exponent  (time ~ n^exponent)")
        ax.set_title(f"{spec['title']}: exponent")
        ax.legend(loc="upper right", fontsize=7)
    _finish_layout(fig)
    return fig


def fig_cutoff_sweep(run: Run):
    """Time against the recursion cutoff. Each algorithm needs its own best cutoff."""
    df = run.tables["cutoff-sweep"]
    groups = [("matrix", ["mm_recursive", "mm_strassen"], "mm_loops", "base block size (cutoff)"),
              ("poly", ["poly_recursive", "poly_karatsuba"], "poly_schoolbook", "base length (cutoff)")]
    groups = [g for g in groups if any(a in set(df.algorithm) for a in g[1])]
    if not groups:
        raise NotApplicable("cutoff-sweep has no recursive rows")
    fig, axes = plt.subplots(1, len(groups), figsize=(4.2 * len(groups) + 0.6, 3.7),
                             layout="constrained", squeeze=False)
    for ax, (problem, algs, baseline, xlabel) in zip(axes[0], groups):
        sizes = sorted(df[df.algorithm.isin(algs)].n.unique())
        shades = np.linspace(1.0, 0.45, len(sizes))
        for alg in algs:
            st, label, _ = ALGORITHMS[alg]
            for n, shade in zip(sizes, shades):
                sub = df[(df.algorithm == alg) & (df.n == n)].sort_values("tile_size")
                if sub.empty:
                    continue
                ax.plot(sub.tile_size, sub.median_ms, color=st["color"], linestyle=st["linestyle"],
                        marker=st["marker"], alpha=shade, label=f"{label}, n = {int(n)}")
                best = sub.loc[sub.median_ms.idxmin()]
                ax.plot([best.tile_size], [best.median_ms], marker="*", markersize=11, color="black",
                        zorder=5)
        for n, shade in zip(sizes, shades):
            base = df[(df.algorithm == baseline) & (df.n == n)]
            if len(base):
                ax.axhline(float(base.median_ms.iloc[0]), color=style.GREY, linestyle=":", alpha=shade,
                           label=f"{ALGORITHMS[baseline][1]}, n = {int(n)}")
        ax.set_xscale("log", base=2)
        ax.xaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: f"{int(v)}"))
        ax.set_xticks(sorted(df[df.algorithm.isin(algs)].tile_size.unique()))
        ax.xaxis.set_minor_locator(mticker.NullLocator())
        _log_y(ax)
        ax.set_xlabel(xlabel)
        ax.set_ylabel("median time (ms)")
        ax.set_title(f"{PROBLEMS[problem]['title']}: ★ = best cutoff")
        ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.2), ncol=2, fontsize=6)
    _finish_layout(fig)
    return fig


def fig_accuracy(run: Run):
    """Rounding error of the matrix algorithms against a long double reference, with the rigorous bounds.

    Left: largest error against n (cutoff 64). Right: Strassen's error at one size against the
    cutoff, i.e. against the number of recursion levels (smaller cutoff = more levels).
    """
    df = run.tables["matrix-accuracy"]
    strassen = df[df.algorithm == "mm_strassen"]
    # the cutoff used for the series over n: the one that appears at the most sizes
    default_cutoff = int(strassen.groupby("cutoff").n.nunique().idxmax()) if len(strassen) else 64
    by_cutoff = strassen.groupby("n").cutoff.nunique()
    cutoff_sizes = [int(n) for n in by_cutoff[by_cutoff >= 3].index]

    panels = 2 if cutoff_sizes else 1
    fig, axes = plt.subplots(1, panels, figsize=(4.4 * panels + 0.6, 3.8), layout="constrained", squeeze=False)

    ax = axes[0][0]
    markers = {"mm_loops": "x", "mm_recursive": "s", "mm_strassen": "o"}
    for alg in MATRIX:
        sub = df[df.algorithm == alg]
        if alg == "mm_strassen":
            sub = sub[sub.cutoff == default_cutoff]
        sub = sub.sort_values("n")
        if sub.empty:
            continue
        st, label, _ = ALGORITHMS[alg]
        ax.plot(sub.n, sub.max_abs_err, label=label, **{**st, "marker": markers[alg]},
                markersize=4 if alg != "mm_recursive" else 7, markerfacecolor="none" if alg == "mm_recursive" else None)
        if alg != "mm_loops":  # loops and the 8-way recursion have the same bound and the same error
            ax.plot(sub.n, sub.error_bound, color=st["color"], linestyle=(0, (1, 2)), linewidth=0.9, alpha=0.8,
                    label="worst-case bound, " + ("Strassen" if alg == "mm_strassen" else "standard / 8-way"))
    ax.set_xscale("log", base=2)
    ax.set_yscale("log")
    ax.xaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: f"{int(v)}"))
    # label the powers of two only: the odd sizes (100, 255, 1000) would overlap their neighbours
    ax.set_xticks([int(n) for n in sorted(df.n.unique()) if int(n) & (int(n) - 1) == 0])
    ax.tick_params(axis="x", labelsize=7)
    ax.xaxis.set_minor_locator(mticker.NullLocator())
    ax.set_xlabel("matrix size n")
    ax.set_ylabel("largest error |C − C_exact|")
    ax.set_title(f"Rounding error (cutoff {default_cutoff}; random data in [−1, 1])")
    ax.legend(loc="upper left", fontsize=7)

    if cutoff_sizes:
        n = max(cutoff_sizes)
        ax = axes[0][1]
        sub = strassen[strassen.n == n].sort_values("cutoff")
        st, label, _ = ALGORITHMS["mm_strassen"]
        ax.plot(sub.cutoff, sub.max_abs_err, label=label, **st)
        ax.plot(sub.cutoff, sub.error_bound, color=st["color"], linestyle=(0, (1, 2)), linewidth=0.9,
                label="worst-case bound")
        plain = df[(df.algorithm == "mm_loops") & (df.n == n)]
        if len(plain):
            ax.axhline(float(plain.max_abs_err.iloc[0]), color=style.GREY, linestyle=":",
                       label="standard loops")
        ax.set_xscale("log", base=2)
        ax.set_yscale("log")
        ax.xaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: f"{int(v)}"))
        ax.set_xticks(sorted(sub.cutoff.unique()))
        ax.xaxis.set_minor_locator(mticker.NullLocator())
        ax.set_xlabel("base block size (cutoff)   ← more recursion levels")
        ax.set_ylabel("largest error |C − C_exact|")
        ax.set_title(f"Strassen at n = {n}: error against recursion depth")
        ax.legend(loc="upper right", fontsize=7)
    _finish_layout(fig)
    return fig


# ---------------------------------------------------------------------------- diagrams

def diagram_recursion_counts():
    """Number of base-case multiplications after k levels: why 7 beats 8 and 3 beats 4."""
    levels = np.arange(0, 11)
    fig, axes = plt.subplots(1, 2, figsize=(7.4, 3.4), layout="constrained")
    for ax, (slow, fast, name, slow_label, fast_label) in zip(
        axes,
        [(8, 7, "matrices", "8 products per level", "7 products per level (Strassen)"),
         (4, 3, "polynomials", "4 products per level", "3 products per level (Karatsuba)")],
    ):
        ax.plot(levels, slow**levels, color=style.BLUE, linestyle="--", marker="s", label=slow_label)
        ax.plot(levels, fast**levels, color=style.VERMILLION, marker="o", label=fast_label)
        ax.set_yscale("log")
        ax.set_xlabel("recursion depth k   (problem size n / 2^k)")
        ax.set_ylabel("sub-problems at depth k")
        ratio = (fast / slow) ** levels[-1]
        ax.text(0.97, 0.06, f"at depth {levels[-1]}, the fast version has\nonly {ratio:.2f}× as many sub-problems",
                transform=ax.transAxes, ha="right", va="bottom", fontsize=7)
        ax.set_title(f"{name}: {slow} vs {fast} calls  →  n^{math.log2(slow):.0f} vs n^{math.log2(fast):.3f}")
        ax.legend(loc="upper left", fontsize=7)
    return fig


FIGURES = {
    "overview": (fig_overview, []),
    "speedup": (fig_speedup, []),
    "normalised": (fig_normalised, []),
    "exponents": (fig_exponents, []),
    "cutoff_sweep": (fig_cutoff_sweep, ["cutoff-sweep"]),
    "accuracy": (fig_accuracy, ["matrix-accuracy"]),
}

DIAGRAMS = {
    "recursion_counts": diagram_recursion_counts,
}
