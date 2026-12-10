"""Figures for experiment 02 (merge sort: recursive vs iterative vs interval).

Tables: timings, cache-counters. Columns of timings match experiment 01
(n, algorithm, tile_size, repetitions, median_ms, gflops, checksum); gflops holds
million elements sorted per second.
"""

from __future__ import annotations

import matplotlib.pyplot as plt
import matplotlib.ticker as mticker
from matplotlib.patches import FancyBboxPatch, Rectangle

from . import style
from .data import NotApplicable, Run, fmt_bytes

REC = "recursive"
IT = "iterative"
IV = "interval"

REC_STYLE = {"color": style.BLUE, "linestyle": "--", "marker": "s", "label": "recursive (top-down)"}
IT_STYLE = {"color": style.VERMILLION, "linestyle": "-", "marker": "o", "label": "iterative (bottom-up)"}
IV_STYLE = {"color": style.GREEN, "linestyle": "-.", "marker": "D", "label": "interval (trailing 1s)"}

ALL = ((REC, REC_STYLE), (IT, IT_STYLE), (IV, IV_STYLE))


def _finish_layout(fig, bottom: float = 0.04) -> None:
    engine = fig.get_layout_engine()
    if engine is not None:
        engine.set(rect=(0, bottom, 1, 1 - bottom))


_SUPERSCRIPT = str.maketrans("0123456789", "⁰¹²³⁴⁵⁶⁷⁸⁹")


def _format_power_of_two(value, _pos=None) -> str:
    """Tick label for a power-of-two length.

    ScalarFormatter on a log axis switches on a 1e6 offset once n passes about
    a million, so the ticks read 0.001, 0.004, … instead of 1024, 4096, ….
    """
    n = int(round(value))
    if n > 0 and (n & (n - 1)) == 0:
        return "2" + str(n.bit_length() - 1).translate(_SUPERSCRIPT)
    return str(n)


def _power_of_two_axis(ax, values, axis: str = "x") -> None:
    values = sorted(set(int(v) for v in values))
    formatter = mticker.FuncFormatter(_format_power_of_two)
    if axis == "x":
        ax.set_xscale("log", base=2)
        ax.set_xticks(values)
        ax.xaxis.set_major_formatter(formatter)
        ax.xaxis.set_minor_locator(mticker.NullLocator())
    else:
        ax.set_yscale("log", base=2)
        ax.set_yticks(values)
        ax.yaxis.set_major_formatter(formatter)
        ax.yaxis.set_minor_locator(mticker.NullLocator())


def _plain_log_yaxis(ax) -> None:
    ax.set_yscale("log")
    ax.yaxis.set_major_formatter(mticker.FuncFormatter(lambda v, _: f"{v:g}"))
    ax.yaxis.set_minor_locator(mticker.NullLocator())


def _cache_boundaries(run: Run) -> list[tuple[float, str]]:
    """n where the working set (array + temp = 16n bytes) crosses each cache size."""
    out = []
    for name, size in run.machine.caches():
        n = size / 16  # bytes / (2 * 8-byte elements)
        out.append((n, f"{name} ({fmt_bytes(size)})"))
    return out


def _vlines(ax, positions: list[tuple[float, str]], lo: float, hi: float) -> None:
    for x, label in positions:
        if lo <= x <= hi:
            ax.axvline(x, color="#888888", linestyle=":", linewidth=0.9, zorder=0)
            ax.text(x, 0.98, label, transform=ax.get_xaxis_transform(), rotation=90,
                    va="top", ha="right", fontsize=6, color="#555555")


def _ms(df, n: int, algorithm: str) -> float | None:
    sub = df[(df.n == n) & (df.algorithm == algorithm)]
    if len(sub) == 0:
        return None
    return float(sub.median_ms.iloc[0])


def fig_overview_time_vs_n(run: Run):
    """Median time against n for the available mergesort versions."""
    df = run.tables["timings"]
    fig, ax = plt.subplots(figsize=(6.2, 3.6), layout="constrained")
    for name, st in ALL:
        sub = df[df.algorithm == name].sort_values("n")
        if sub.empty:
            continue
        ax.plot(sub.n, sub.median_ms, **st)
    ns = sorted(df.n.unique())
    _power_of_two_axis(ax, ns)
    _plain_log_yaxis(ax)
    _vlines(ax, _cache_boundaries(run), min(ns), max(ns))
    ax.set_xlabel("array length n (int64)")
    ax.set_ylabel("median time (ms)")
    ax.set_title("Merge sort: recursive vs iterative vs interval")
    ax.legend(loc="upper left")
    _finish_layout(fig)
    return fig


def fig_ratio_vs_n(run: Run):
    """Time ratios against recursive (>1 means recursive is faster)."""
    df = run.tables["timings"]
    series = []
    for name, color, marker, label in (
        (IT, style.VERMILLION, "o", "iterative / recursive"),
        (IV, style.GREEN, "D", "interval / recursive"),
    ):
        ns, ratios = [], []
        for n in sorted(df.n.unique()):
            rec_ms = _ms(df, int(n), REC)
            other_ms = _ms(df, int(n), name)
            if rec_ms is None or other_ms is None:
                continue
            ns.append(int(n))
            ratios.append(other_ms / rec_ms)
        if ns:
            series.append((ns, ratios, color, marker, label))

    if not series:
        raise NotApplicable("timings has no paired rows against recursive")

    fig, ax = plt.subplots(figsize=(6.2, 3.6), layout="constrained")
    all_ns = sorted({n for ns, _, _, _, _ in series for n in ns})
    for ns, ratios, color, marker, label in series:
        ax.plot(ns, ratios, color=color, marker=marker, linestyle="-", label=label)
    ax.axhline(1.0, color=style.GREY, linestyle="--", linewidth=1.0, label="equal time")
    ax.fill_between(all_ns, 1.0 - style.NOISE_BAND, 1.0 + style.NOISE_BAND,
                     color=style.GREY, alpha=0.15, label="±10% noise band")
    _power_of_two_axis(ax, all_ns)
    _vlines(ax, _cache_boundaries(run), min(all_ns), max(all_ns))
    ax.set_xlabel("array length n (int64)")
    ax.set_ylabel("time(version) / time(recursive)")
    ax.set_title("Discrepancy vs n (>1 → recursive faster)")
    ax.legend(loc="best")
    _finish_layout(fig)
    return fig


def fig_throughput_vs_n(run: Run):
    """Million elements sorted per second against n."""
    df = run.tables["timings"]
    fig, ax = plt.subplots(figsize=(6.2, 3.6), layout="constrained")
    for name, st in ALL:
        sub = df[df.algorithm == name].sort_values("n")
        if sub.empty:
            continue
        ax.plot(sub.n, sub.gflops, **st)
    ns = sorted(df.n.unique())
    _power_of_two_axis(ax, ns)
    _vlines(ax, _cache_boundaries(run), min(ns), max(ns))
    ax.set_xlabel("array length n (int64)")
    ax.set_ylabel("million elements / s")
    ax.set_title("Throughput vs n")
    ax.legend(loc="best")
    _finish_layout(fig)
    return fig


def fig_cache_misses(run: Run):
    """L1 miss rate and L2 misses (perf cache-misses on Zen 2) for all versions."""
    df = run.tables["cache-counters"]
    fig, axes = plt.subplots(1, 2, figsize=(7.2, 3.4), layout="constrained")

    for name, st in ALL:
        sub = df[df.algorithm == name].sort_values("n")
        if sub.empty:
            continue
        axes[0].plot(sub.n, sub.l1_miss_rate_pct, **st)
        axes[1].plot(sub.n, sub.cache_misses_per_run, **st)

    ns = sorted(df.n.unique())
    for ax in axes:
        _power_of_two_axis(ax, ns)
        _vlines(ax, _cache_boundaries(run), min(ns), max(ns))
        ax.set_xlabel("n")

    axes[0].set_ylabel("L1 load miss rate (%)")
    axes[0].set_title("L1 data miss rate")
    axes[0].legend(loc="best", fontsize=7)

    _plain_log_yaxis(axes[1])
    axes[1].yaxis.set_major_formatter(mticker.FuncFormatter(
        lambda v, _: f"{v/1e6:g}M" if v >= 1e6 else (f"{v/1e3:g}k" if v >= 1e3 else f"{v:g}")))
    axes[1].set_ylabel("misses per sort (perf cache-misses)")
    axes[1].set_title("L2 misses (Zen 2: cache-misses)")

    fig.suptitle("Cache counters: mergesort schedules", fontsize=9)
    _finish_layout(fig)
    return fig


def fig_misses_per_element(run: Run):
    """L2 misses per element — iterative pays extra full-array passes; interval ≈ recursive."""
    df = run.tables["cache-counters"]
    fig, ax = plt.subplots(figsize=(6.2, 3.6), layout="constrained")
    for name, st in ALL:
        sub = df[df.algorithm == name].sort_values("n")
        if sub.empty:
            continue
        ax.plot(sub.n, sub.cache_misses_per_run / sub.n, **st)
    ns = sorted(df.n.unique())
    _power_of_two_axis(ax, ns)
    _vlines(ax, _cache_boundaries(run), min(ns), max(ns))
    ax.set_xlabel("array length n (int64)")
    ax.set_ylabel("L2 misses / element")
    ax.set_title("Cache misses normalised by n")
    ax.legend(loc="best")
    _finish_layout(fig)
    return fig


def fig_l1_loads(run: Run):
    """L1 loads per sort — all versions should be in the same ballpark (same merge work)."""
    df = run.tables["cache-counters"]
    fig, ax = plt.subplots(figsize=(6.2, 3.6), layout="constrained")
    for name, st in ALL:
        sub = df[df.algorithm == name].sort_values("n")
        if sub.empty:
            continue
        ax.plot(sub.n, sub.l1_loads_per_run / sub.n, **st)
    ns = sorted(df.n.unique())
    _power_of_two_axis(ax, ns)
    ax.set_xlabel("array length n (int64)")
    ax.set_ylabel("L1 loads / element")
    ax.set_title("L1 loads per element (sanity: similar work)")
    ax.legend(loc="best")
    _finish_layout(fig)
    return fig


# ----------------------------------------------------------------------------- diagrams

def diagram_bottom_up_passes():
    """Conceptual: iterative passes over powers of 2 vs recursive locality."""
    fig, axes = plt.subplots(2, 1, figsize=(7.0, 4.2), layout="constrained",
                             gridspec_kw={"height_ratios": [1.1, 1]})

    # Top: one iterative outer-loop pass (width = 4 → merge pairs of blocks of 4)
    ax = axes[0]
    ax.set_xlim(0, 16)
    ax.set_ylim(0, 3)
    ax.set_aspect("equal")
    ax.axis("off")
    ax.set_title("Iterative (bottom-up): each outer pass walks the whole array", fontsize=9, loc="left")

    for i in range(16):
        ax.add_patch(Rectangle((i, 1.2), 0.95, 0.9, facecolor="#EEEEEE", edgecolor="#333333", linewidth=0.6))
        ax.text(i + 0.45, 1.55, str(i), ha="center", va="center", fontsize=7)
    # brackets for width-4 merges
    for start, c in ((0, "#0072B2"), (8, "#56B4E9")):
        ax.annotate("", xy=(start + 7.9, 0.9), xytext=(start, 0.9),
                    arrowprops=dict(arrowstyle="-", color=c, lw=2))
        ax.text(start + 4, 0.35, f"merge [{start}:{start+4}) with [{start+4}:{start+8})",
                ha="center", fontsize=7, color=c)
    ax.text(8, 2.55, "pass with width = 4 (one of log₂ n passes over all of A)", ha="center", fontsize=8)

    # Bottom: recursive — once a subarray fits, stay on it
    ax = axes[1]
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 4)
    ax.axis("off")
    ax.set_title("Recursive (top-down): finish a fitting subarray while it stays in cache", fontsize=9, loc="left")

    def box(x, y, w, h, text, fc):
        ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=0.05",
                                    facecolor=fc, edgecolor="#333333", linewidth=0.8))
        ax.text(x + w / 2, y + h / 2, text, ha="center", va="center", fontsize=7)

    box(3.5, 3.0, 3.0, 0.7, "sort A[0:n)", "#DDEEFF")
    box(1.0, 1.8, 3.0, 0.7, "sort left half", "#BBDDFF")
    box(6.0, 1.8, 3.0, 0.7, "sort right half", "#BBDDFF")
    box(0.2, 0.4, 2.2, 0.7, "fits → stay", "#009E7333")
    box(2.6, 0.4, 2.2, 0.7, "fits → stay", "#009E7333")
    box(5.4, 0.4, 2.2, 0.7, "fits → stay", "#009E7333")
    box(7.8, 0.4, 2.0, 0.7, "fits → stay", "#009E7333")
    ax.plot([5.0, 2.5], [3.0, 2.5], color="#555555", lw=0.8)
    ax.plot([5.0, 7.5], [3.0, 2.5], color="#555555", lw=0.8)
    ax.plot([2.5, 1.3], [1.8, 1.1], color="#555555", lw=0.8)
    ax.plot([2.5, 3.7], [1.8, 1.1], color="#555555", lw=0.8)
    ax.plot([7.5, 6.5], [1.8, 1.1], color="#555555", lw=0.8)
    ax.plot([7.5, 8.8], [1.8, 1.1], color="#555555", lw=0.8)

    return fig


def diagram_interval_trailing_ones():
    """Conceptual: for each odd b, trailing 1s decide which [a,b] merges fire."""
    fig, ax = plt.subplots(figsize=(7.0, 3.6), layout="constrained")
    ax.set_xlim(0, 10)
    ax.set_ylim(0, 5)
    ax.axis("off")
    ax.set_title("Interval schedule: trailing 1s in b select the recursive merge order",
                 fontsize=9, loc="left")

    rows = [
        ("b=1  0001", "1 trailing 1", ["[0,1]"]),
        ("b=3  0011", "2 trailing 1s", ["[2,3]", "[0,3]"]),
        ("b=5  0101", "1 trailing 1", ["[4,5]"]),
        ("b=7  0111", "3 trailing 1s", ["[6,7]", "[4,7]", "[0,7]"]),
    ]
    colors = ["#DDEEFF", "#BBDDFF", "#DDEEFF", "#009E7333"]
    for row_i, ((left, mid, intervals), fc) in enumerate(zip(rows, colors)):
        y = 4.2 - row_i * 1.0
        ax.add_patch(FancyBboxPatch((0.2, y - 0.35), 2.6, 0.7, boxstyle="round,pad=0.04",
                                    facecolor=fc, edgecolor="#333333", linewidth=0.7))
        ax.text(1.5, y, left, ha="center", va="center", fontsize=8, family="monospace")
        ax.text(3.6, y, mid, ha="left", va="center", fontsize=8, color="#555555")
        x = 6.0
        for label in intervals:
            ax.add_patch(FancyBboxPatch((x, y - 0.28), 1.15, 0.56, boxstyle="round,pad=0.03",
                                        facecolor="#FFFFFF", edgecolor="#333333", linewidth=0.7))
            ax.text(x + 0.575, y, label, ha="center", va="center", fontsize=7)
            x += 1.25

    ax.text(5.0, 0.35,
            "Same order as recursive mergesort; implemented with a for-loop over b (no call stack).",
            ha="center", fontsize=8, color="#333333")
    return fig


FIGURES = {
    "overview_time_vs_n": (fig_overview_time_vs_n, ["timings"]),
    "ratio_vs_n": (fig_ratio_vs_n, ["timings"]),
    "throughput_vs_n": (fig_throughput_vs_n, ["timings"]),
    "cache_misses": (fig_cache_misses, ["cache-counters"]),
    "misses_per_element": (fig_misses_per_element, ["cache-counters"]),
    "l1_loads": (fig_l1_loads, ["cache-counters"]),
}

DIAGRAMS = {
    "bottom_up_passes": diagram_bottom_up_passes,
    "interval_trailing_ones": diagram_interval_trailing_ones,
}
