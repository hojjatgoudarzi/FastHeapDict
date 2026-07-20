"""
    Create publication/report-ready plots from extended_benchmark_results.csv.

    The script reads the CSV produced by the FastHeapDict benchmark code and creates
    the existing Experiment 1-3 figures plus improved Experiment 4 figures.

    For Experiment 4, it now creates:

        1. Speedup vs heapq duplicates for all non-baseline methods.
        2. Median runtime by method across randomized graph seeds.
        3. Median time relative to FastHeapDict across randomized graph seeds.

    Usage on Windows PowerShell:

        py ".\\plot_benchmark_results.py" --csv ".\\extended_benchmark_results.csv" --outdir ".\\plots"

    Usage on Linux/macOS:

        python3 "./plot_benchmark_results.py" --csv "./extended_benchmark_results.csv" --outdir "./plots"
"""

from __future__ import annotations

__author__ = "Hojjat Torabi Goudarzi"

import argparse
from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd


EXP1 = "Experiment 1: changing number of nodes"
EXP2 = "Experiment 2: changing density ratio"
EXP3 = "Experiment 3: priority queue comparison"
EXP4 = "Experiment 4: randomized dense stress graphs"
FAST = "FastHeapDict"
HEAPQ = "heapq_duplicates"

PRETTY = {
    FAST: "FastHeapDict",
    HEAPQ: "heapq duplicates",
    "pqdict": "pqdict",
    "heapdict": "heapdict",
}

COLOR = {
    FAST: "tab:blue",
    "pqdict": "tab:green",
    HEAPQ: "tab:orange",
    "heapdict": "tab:red",
}

GRID_ALPHA = 0.16

plt.rcParams.update({
    "figure.dpi": 120,
    "savefig.dpi": 300,
    "axes.titlesize": 15,
    "axes.labelsize": 12,
    "legend.fontsize": 10,
    "xtick.labelsize": 10,
    "ytick.labelsize": 10,
})


def style_axes(ax, *, grid_axis: str = "y") -> None:

    """
        Apply a consistent, paper-friendly axis style.

    """

    ax.set_axisbelow(True)
    ax.grid(True, axis=grid_axis, alpha=GRID_ALPHA, linewidth=0.8)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


def save_figure(fig, output: Path) -> Path:

    """
        Save one plot with consistent margins and resolution.

    """

    fig.tight_layout()
    fig.savefig(output, dpi=300, bbox_inches="tight")
    plt.close(fig)
    return output


def load_results(csv_path: Path) -> pd.DataFrame:

    """
        Load benchmark CSV and normalize numeric columns.

    """

    df = pd.read_csv(csv_path, encoding="utf-8-sig")

    numeric_columns = [
        "trial",
        "n",
        "edges",
        "max_edges",
        "requested_density_ratio",
        "actual_density_ratio",
        "alpha_E_over_V2",
        "active_sinks",
        "seconds",
        "updates",
        "pops",
        "duplicate_pops",
        "max_heap_size",
        "distance",
    ]

    for column in numeric_columns:
        if column in df.columns:
            df[column] = pd.to_numeric(df[column], errors="coerce")

    required = {"experiment", "method", "seconds"}
    missing = required - set(df.columns)
    if missing:
        raise ValueError(f"Missing required columns: {sorted(missing)}")

    return df


def median_runtime_table(df: pd.DataFrame, experiment: str, index_column: str) -> pd.DataFrame:

    """
        Return a wide table of median seconds for one experiment.

    """

    sub = df[df["experiment"] == experiment]
    if sub.empty:
        raise ValueError(f"No rows found for {experiment!r}")

    table = (
        sub.groupby([index_column, "method"], as_index=True)["seconds"]
        .median()
        .unstack("method")
        .sort_index()
    )

    return table


def plot_experiment_1(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 1: plot median runtime vs number of nodes.

    """

    table = median_runtime_table(df, EXP1, "n")
    for method in (FAST, HEAPQ):
        if method not in table.columns:
            raise ValueError(f"Experiment 1 is missing method {method!r}")

    speedup = table[HEAPQ] / table[FAST]

    fig, ax = plt.subplots(figsize=(8.8, 5.4))
    ax.plot(
        table.index,
        table[FAST],
        marker="o",
        linewidth=2.2,
        color=COLOR[FAST],
        label="FastHeapDict",
    )
    ax.plot(
        table.index,
        table[HEAPQ],
        marker="s",
        linewidth=2.2,
        color=COLOR[HEAPQ],
        label="heapq duplicates",
    )

    for n, y, sp in zip(table.index, table[FAST], speedup):
        ax.annotate(
            f"{sp:.2f}x",
            xy=(n, y),
            xytext=(0, 8),
            textcoords="offset points",
            ha="center",
            fontsize=9,
        )

    ax.set_title("Experiment 1: Runtime as the number of nodes increases")
    ax.set_xlabel("Number of vertices (V)")
    ax.set_ylabel("Median runtime (seconds)")
    style_axes(ax, grid_axis="both")
    ax.legend(frameon=True)
    ax.margins(x=0.05)

    output = outdir / "experiment_1_nodes_runtime.png"
    return save_figure(fig, output)


def plot_experiment_2(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 2: plot speedup vs density ratio.

    """

    table = median_runtime_table(df, EXP2, "requested_density_ratio")

    for method in (FAST, HEAPQ):
        if method not in table.columns:
            raise ValueError(f"Experiment 2 is missing method {method!r}")

    speedup = table[HEAPQ] / table[FAST]
    working = speedup[speedup > 1.0]
    smallest_working_density = working.index.min() if not working.empty else None

    fig, ax = plt.subplots(figsize=(8.8, 5.4))
    ax.plot(
        speedup.index,
        speedup.values,
        marker="o",
        linewidth=2.2,
        color=COLOR[FAST],
        label="heapq duplicates / FastHeapDict",
        zorder=3,
    )
    ax.axhline(
        1.0,
        linestyle="--",
        linewidth=1.4,
        color=COLOR[FAST],
        label="break-even",
        zorder=2,
    )

    if smallest_working_density is not None:
        y = speedup.loc[smallest_working_density]
        ax.scatter([smallest_working_density], [y], s=70, color=COLOR[FAST], zorder=4)
        ax.annotate(
            f"lowest tested density\n{smallest_working_density:.3f}, {y:.2f}x",
            xy=(smallest_working_density, y),
            xytext=(26, 16),
            textcoords="offset points",
            arrowprops={"arrowstyle": "->", "lw": 0.9, "color": "0.25"},
            bbox={"boxstyle": "round,pad=0.25", "fc": "white", "ec": "0.85", "alpha": 0.95},
            fontsize=9,
        )

    ax.set_title("Experiment 2: Speedup as density changes")
    ax.set_xlabel("Density ratio relative to the complete graph")
    ax.set_ylabel("Speedup over heapq duplicates")
    style_axes(ax, grid_axis="both")
    ax.legend(frameon=True)
    ax.margins(x=0.05, y=0.15)

    output = outdir / "experiment_2_density_speedup.png"
    return save_figure(fig, output)


def plot_experiment_3(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 3: plot median runtime by priority queue implementation.

    """

    sub = df[df["experiment"] == EXP3]
    if sub.empty:
        raise ValueError(f"No rows found for {EXP3!r}")

    med = sub.groupby("method")["seconds"].median().sort_values()
    fast_time = med.get(FAST)

    labels = [PRETTY.get(method, method) for method in med.index]
    colors = [COLOR.get(method, "tab:gray") for method in med.index]

    fig, ax = plt.subplots(figsize=(8.8, 5.4))
    bars = ax.bar(labels, med.values, color=colors, zorder=3)

    for bar, method, value in zip(bars, med.index, med.values):
        if fast_time and method != FAST:
            label = f"{value:.3f}s\n{value / fast_time:.2f}x slower"
        else:
            label = f"{value:.3f}s"
        ax.annotate(
            label,
            xy=(bar.get_x() + bar.get_width() / 2, value),
            xytext=(0, 5),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=9,
        )

    ax.set_title("Experiment 3: Priority-queue implementation comparison")
    ax.set_xlabel("Priority queue implementation")
    ax.set_ylabel("Median runtime (seconds)")
    ax.set_ylim(0, med.max() * 1.18)
    style_axes(ax, grid_axis="y")
    ax.tick_params(axis="x", rotation=18)

    output = outdir / "experiment_3_priority_queue_runtime.png"
    return save_figure(fig, output)


def seed_sort_key(label: object) -> object:

    """
        Sort graph labels such as 'seed=11, n=1500, density=0.25' by seed.

    """

    text = str(label)
    if "seed=" in text:
        try:
            return int(text.split("seed=", 1)[1].split(",", 1)[0])
        except ValueError:
            return text
    return text


def experiment_4_table(df: pd.DataFrame) -> pd.DataFrame:

    """
        Return the median runtime table for Experiment 4 sorted by graph seed.

    """

    table = median_runtime_table(df, EXP4, "graph_label")
    table = table.loc[sorted(table.index, key=seed_sort_key)]
    return table


def experiment_4_methods(table: pd.DataFrame) -> list[str]:

    """
        Keep a stable method order for Experiment 4 plots.

    """

    preferred_order = [FAST, "pqdict", HEAPQ, "heapdict"]
    methods = [method for method in preferred_order if method in table.columns]
    methods += [method for method in table.columns if method not in methods]
    return methods


def plot_experiment_4(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 4: plot speedup vs heapq duplicates for all non-baseline methods.

        This updates the earlier single-series plot and shows how FastHeapDict,
        pqdict, and heapdict compare with the heapq duplicate-entry baseline
        across randomized graph seeds.

    """

    table = experiment_4_table(df)
    if HEAPQ not in table.columns:
        raise ValueError(f"Experiment 4 is missing method {HEAPQ!r}")

    methods = [method for method in experiment_4_methods(table) if method != HEAPQ]
    labels = [str(label).split(",", 1)[0] for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.24, 0.80 / max(1, len(methods)))
    start = -width * (len(methods) - 1) / 2

    fig, ax = plt.subplots(figsize=(9.4, 5.6))

    for index, method in enumerate(methods):
        speedup = table[HEAPQ] / table[method]
        offset = start + index * width
        positions = [x + offset for x in x_positions]
        bars = ax.bar(
            positions,
            speedup.values,
            width=width,
            label=PRETTY.get(method, method),
            color=COLOR.get(method),
        )

        for bar, value in zip(bars, speedup.values):
            ax.annotate(
                f"{value:.2f}x",
                xy=(bar.get_x() + bar.get_width() / 2, value),
                xytext=(0, 5),
                textcoords="offset points",
                ha="center",
                va="bottom",
                fontsize=8,
            )

    ax.axhline(1.0, linestyle="--", linewidth=1.5, label="heapq baseline")
    ax.set_title("Experiment 4: Speedup over heapq duplicates across randomized graphs")
    ax.set_xlabel("Random graph seed")
    ax.set_ylabel("Speedup vs heapq duplicates")
    ax.set_xticks(x_positions)
    ax.set_xticklabels(labels)
    ymax = max((table[HEAPQ] / table[method]).max() for method in methods)
    ax.set_ylim(0, max(1.05, ymax * 1.18))
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, frameon=True)

    output = outdir / "experiment_4_randomized_graphs_speedup.png"
    return save_figure(fig, output)


def plot_experiment_4_runtime_by_method(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 4: plot median runtime by method for each random graph seed.

        This plot complements the speedup plot. The speedup plot summarizes the
        ratio, while this plot shows the actual median running times of every
        method that appears in Experiment 4.

    """

    table = experiment_4_table(df)
    methods = experiment_4_methods(table)

    if not methods:
        raise ValueError(f"Experiment 4 has no methods to plot")

    labels = [str(label).split(",", 1)[0] for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.18, 0.80 / len(methods))
    start = -width * (len(methods) - 1) / 2

    fig, ax = plt.subplots(figsize=(10.0, 5.8))

    for index, method in enumerate(methods):
        offset = start + index * width
        positions = [x + offset for x in x_positions]
        bars = ax.bar(
            positions,
            table[method].values,
            width=width,
            label=PRETTY.get(method, method),
            color=COLOR.get(method),
        )

        for bar, value in zip(bars, table[method].values):
            ax.annotate(
                f"{value:.3f}s",
                xy=(bar.get_x() + bar.get_width() / 2, value),
                xytext=(0, 5),
                textcoords="offset points",
                ha="center",
                va="bottom",
                fontsize=7,
            )

    ax.set_title("Experiment 4: Runtime comparison across randomized graphs")
    ax.set_xlabel("Random graph seed")
    ax.set_ylabel("Median runtime (seconds)")
    ax.set_xticks(x_positions)
    ax.set_xticklabels(labels)
    ax.set_ylim(0, table[methods].max().max() * 1.18)
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, title="Method", frameon=True)

    output = outdir / "experiment_4_randomized_graphs_runtime_by_method.png"
    return save_figure(fig, output)


def plot_experiment_4_relative_to_fast(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Experiment 4: plot median runtime relative to FastHeapDict.

        This extra figure is useful for article-style presentation because it
        makes the FastHeapDict baseline explicit and shows how much slower the
        other methods are across randomized graph seeds.

    """

    table = experiment_4_table(df)
    if FAST not in table.columns:
        raise ValueError(f"Experiment 4 is missing method {FAST!r}")

    methods = experiment_4_methods(table)
    labels = [str(label).split(",", 1)[0] for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.18, 0.80 / len(methods))
    start = -width * (len(methods) - 1) / 2

    fig, ax = plt.subplots(figsize=(10.0, 5.8))

    for index, method in enumerate(methods):
        relative = table[method] / table[FAST]
        offset = start + index * width
        positions = [x + offset for x in x_positions]
        bars = ax.bar(
            positions,
            relative.values,
            width=width,
            label=PRETTY.get(method, method),
            color=COLOR.get(method),
        )

        for bar, value in zip(bars, relative.values):
            ax.annotate(
                f"{value:.2f}x",
                xy=(bar.get_x() + bar.get_width() / 2, value),
                xytext=(0, 5),
                textcoords="offset points",
                ha="center",
                va="bottom",
                fontsize=7,
            )

    ax.axhline(1.0, linestyle="--", linewidth=1.5, label="FastHeapDict baseline")
    ax.set_title("Experiment 4: Runtime relative to FastHeapDict")
    ax.set_xlabel("Random graph seed")
    ax.set_ylabel("Time / FastHeapDict time")
    ax.set_xticks(x_positions)
    ax.set_xticklabels(labels)
    ax.set_ylim(0, (table[methods].max().max() / table[FAST].min()) * 1.10)
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, frameon=True)

    output = outdir / "experiment_4_randomized_graphs_relative_to_fast.png"
    return save_figure(fig, output)


def write_summary_tables(df: pd.DataFrame, outdir: Path) -> Path:

    """
        Write compact median summaries used by the plots.

    """

    frames = []

    if not df[df["experiment"] == EXP1].empty:
        exp1 = median_runtime_table(df, EXP1, "n")
        exp1["speedup_heapq_over_fast"] = exp1[HEAPQ] / exp1[FAST]
        exp1.insert(0, "experiment", "Experiment 1")
        exp1.insert(1, "x_value", exp1.index)
        frames.append(exp1.reset_index(drop=True))

    if not df[df["experiment"] == EXP2].empty:
        exp2 = median_runtime_table(df, EXP2, "requested_density_ratio")
        exp2["speedup_heapq_over_fast"] = exp2[HEAPQ] / exp2[FAST]
        exp2.insert(0, "experiment", "Experiment 2")
        exp2.insert(1, "x_value", exp2.index)
        frames.append(exp2.reset_index(drop=True))

    if not df[df["experiment"] == EXP3].empty:
        exp3 = df[df["experiment"] == EXP3].groupby("method", as_index=False)["seconds"].median()
        exp3 = exp3.rename(columns={"method": "x_value", "seconds": "median_seconds"})
        exp3.insert(0, "experiment", "Experiment 3")
        frames.append(exp3)

    if not df[df["experiment"] == EXP4].empty:
        exp4 = experiment_4_table(df)
        exp4["speedup_heapq_over_fast"] = exp4[HEAPQ] / exp4[FAST]
        for method in [column for column in exp4.columns if column != FAST]:
            exp4[f"time_vs_fast__{method}"] = exp4[method] / exp4[FAST]
        exp4.insert(0, "experiment", "Experiment 4")
        exp4.insert(1, "x_value", exp4.index)
        frames.append(exp4.reset_index(drop=True))

    summary = pd.concat(frames, ignore_index=True, sort=False)
    output = outdir / "plot_summary_tables.csv"
    summary.to_csv(output, index=False)

    return output


def main() -> None:

    parser = argparse.ArgumentParser()
    parser.add_argument("--csv", required=True, help="Path to extended_benchmark_results.csv")
    parser.add_argument("--outdir", default="plots", help="Directory where plots will be saved")
    args = parser.parse_args()

    csv_path = Path(args.csv)
    outdir = Path(args.outdir)
    outdir.mkdir(parents=True, exist_ok=True)

    df = load_results(csv_path)

    outputs = []

    if not df[df["experiment"] == EXP1].empty:
        outputs.append(plot_experiment_1(df, outdir))

    if not df[df["experiment"] == EXP2].empty:
        outputs.append(plot_experiment_2(df, outdir))

    if not df[df["experiment"] == EXP3].empty:
        outputs.append(plot_experiment_3(df, outdir))

    if not df[df["experiment"] == EXP4].empty:
        outputs.append(plot_experiment_4(df, outdir))
        outputs.append(plot_experiment_4_runtime_by_method(df, outdir))
        outputs.append(plot_experiment_4_relative_to_fast(df, outdir))

    outputs.append(write_summary_tables(df, outdir))

    print("Created files:")
    for output in outputs:
        print(f"  {output}")


if __name__ == "__main__":
    main()
