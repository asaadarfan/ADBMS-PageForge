"""Draws the report's graphs from the CSV files written by run_experiments.sh.

Usage:  python scripts/make_figures.py [results_dir]     (default: results)
Needs:  matplotlib
Writes: <results_dir>/figures/fig1..fig4 as PNG.

This is report tooling only; the simulator itself is C++17.
"""

import csv
import os
import sys

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

POLICIES = ["lru", "clock", "lru2", "arc"]
POLICY_LABEL = {"lru": "LRU", "clock": "Clock", "lru2": "LRU-2", "arc": "ARC"}
# Categorical slots 1-4 of the reference palette, in fixed order; a policy
# keeps its color in every figure.
POLICY_COLOR = {"lru": "#257de0", "clock": "#f47230", "lru2": "#00b894", "arc": "#f2a600"}
INDEX_COLOR = {"hash": "#6a4ce2", "btree": "#008a17"}
INDEX_LABEL = {"hash": "Extendible hash", "btree": "B+tree"}
FRAMES = [32, 128]

TEXT = "#191919"
TEXT_2 = "#666666"
GRID = "#e6e6e6"

plt.rcParams.update({
    "font.size": 9,
    "axes.edgecolor": "#bdbdbd",
    "axes.labelcolor": TEXT_2,
    "axes.titlesize": 10,
    "axes.titlecolor": TEXT,
    "xtick.color": TEXT_2,
    "ytick.color": TEXT_2,
    "legend.frameon": False,
    "figure.dpi": 100,
    "savefig.dpi": 200,
    "savefig.bbox": "tight",
})


def read_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def style_axes(ax):
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    ax.yaxis.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    ax.tick_params(length=0)


def grouped_policy_bars(ax, values, title, ylabel, ymax=None):
    """values[(frames, policy)] -> number. Groups by frame count."""
    n = len(POLICIES)
    width = 0.8 / n
    for i, policy in enumerate(POLICIES):
        xs = [g + (i - (n - 1) / 2) * width for g in range(len(FRAMES))]
        ys = [values[(fr, policy)] for fr in FRAMES]
        ax.bar(xs, ys, width, color=POLICY_COLOR[policy],
               edgecolor="white", linewidth=1.5, label=POLICY_LABEL[policy])
    ax.set_xticks(range(len(FRAMES)))
    ax.set_xticklabels([f"{fr} frames" for fr in FRAMES])
    ax.set_title(title, loc="left")
    if ylabel:
        ax.set_ylabel(ylabel)
    if ymax is not None:
        ax.set_ylim(0, ymax)
    style_axes(ax)


def hit_ratio_panels(rows, panels, out_path, suptitle):
    fig, axes = plt.subplots(1, len(panels), figsize=(3.0 * len(panels), 2.9),
                             sharey=True)
    for k, (ax, (workload, index, title)) in enumerate(zip(axes, panels)):
        vals = {(int(r["frames"]), r["policy"]): float(r["hit_ratio"])
                for r in rows if r["workload"] == workload and r["index"] == index
                and r["status"] == "ok"}
        grouped_policy_bars(ax, vals, title, "Hit ratio" if k == 0 else None, 1.0)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", ncol=4,
               bbox_to_anchor=(0.5, 1.07))
    fig.suptitle(suptitle, y=1.14, fontsize=11, color=TEXT)
    fig.savefig(out_path)
    plt.close(fig)


def fig_reads_per_lookup(phase_rows, out_path):
    """Hash vs B+tree on idx_point: buffer misses per lookup, lookup phase."""
    fig, axes = plt.subplots(1, 2, figsize=(6.4, 2.9), sharey=True)
    gets = 4000
    for k, (ax, frames) in enumerate(zip(axes, FRAMES)):
        width = 0.36
        for j, index in enumerate(["hash", "btree"]):
            ys = []
            for policy in POLICIES:
                r = next(r for r in phase_rows if r["workload"] == "idx_point"
                         and r["index"] == index and int(r["frames"]) == frames
                         and r["policy"] == policy)
                ys.append(int(r["phase_misses"]) / gets)
            xs = [p + (j - 0.5) * width for p in range(len(POLICIES))]
            bars = ax.bar(xs, ys, width, color=INDEX_COLOR[index],
                          edgecolor="white", linewidth=1.5,
                          label=INDEX_LABEL[index])
            # Selective labels: the best policy of each index only.
            best = min(range(len(ys)), key=lambda i: ys[i])
            b = bars[best]
            ax.annotate(f"{ys[best]:.2f}", (b.get_x() + b.get_width() / 2, b.get_height()),
                        xytext=(0, 2), textcoords="offset points",
                        ha="center", va="bottom", fontsize=8, color=TEXT)
        ax.set_xticks(range(len(POLICIES)))
        ax.set_xticklabels([POLICY_LABEL[p] for p in POLICIES])
        ax.set_title(f"{frames} frames", loc="left")
        if k == 0:
            ax.set_ylabel("Buffer misses per lookup")
        style_axes(ax)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", ncol=2, bbox_to_anchor=(0.5, 1.07))
    fig.suptitle("idx_point lookup phase (4,000 gets): misses = pages read from disk",
                 y=1.14, fontsize=11, color=TEXT)
    fig.savefig(out_path)
    plt.close(fig)


def fig_level_misses(level_rows, out_path):
    """B+tree lookups: misses per lookup at each level, root to leaf."""
    fig, axes = plt.subplots(1, 2, figsize=(6.4, 2.9), sharey=True)
    for k, (ax, frames) in enumerate(zip(axes, FRAMES)):
        for policy in POLICIES:
            r = next(r for r in level_rows if r["index"] == "btree"
                     and int(r["frames"]) == frames and r["policy"] == policy)
            gets = int(r["gets"])
            levels = [i for i in range(1, 7) if r.get(f"step{i}")]
            ys = [int(r[f"step{i}"]) / gets for i in levels]
            ax.plot(levels, ys, color=POLICY_COLOR[policy], linewidth=2,
                    marker="o", markersize=5, markeredgecolor="white",
                    markeredgewidth=1, label=POLICY_LABEL[policy])
        ax.set_xticks(range(1, 7))
        ax.set_xticklabels(["1\nroot", "2", "3", "4", "5", "6\nleaf"])
        ax.set_xlabel("B+tree level")
        ax.set_ylim(0, 1.0)
        ax.set_title(f"{frames} frames", loc="left")
        if k == 0:
            ax.set_ylabel("Misses per lookup")
        style_axes(ax)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, loc="upper center", ncol=4, bbox_to_anchor=(0.5, 1.07))
    fig.suptitle("idx_point on the B+tree: where lookups miss (1.0 = every lookup)",
                 y=1.14, fontsize=11, color=TEXT)
    fig.savefig(out_path)
    plt.close(fig)


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    results = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "results")
    out = os.path.join(results, "figures")
    os.makedirs(out, exist_ok=True)

    rows = read_csv(os.path.join(results, "results.csv"))
    phase = read_csv(os.path.join(results, "lookup_phase.csv"))
    levels = read_csv(os.path.join(results, "level_misses.csv"))

    hit_ratio_panels(
        rows,
        [("zipf_reads", "none", "zipf_reads"),
         ("scan_pollution", "none", "scan_pollution"),
         ("mixed", "none", "mixed")],
        os.path.join(out, "fig1_trace_hit_ratio.png"),
        "Buffer traces: hit ratio by policy")
    hit_ratio_panels(
        rows,
        [("idx_point", "hash", "idx_point, extendible hash"),
         ("idx_point", "btree", "idx_point, B+tree"),
         ("idx_range", "btree", "idx_range, B+tree")],
        os.path.join(out, "fig2_index_hit_ratio.png"),
        "Index workloads: hit ratio by policy (whole run)")
    fig_reads_per_lookup(phase, os.path.join(out, "fig3_hash_vs_btree_misses.png"))
    fig_level_misses(levels, os.path.join(out, "fig4_btree_level_misses.png"))
    print(f"figures written to {out}")


if __name__ == "__main__":
    main()
