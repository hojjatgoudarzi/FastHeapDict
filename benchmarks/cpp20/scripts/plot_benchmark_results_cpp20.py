"""
Create publication/report-ready plots from the C++20 FastHeapDict Dijkstra CSV.

This script intentionally follows the visual style of the original Python plotting
script used for the FastHeapDict research project, but it is adapted for the C++20
method names and for the four C++ priority-queue baselines.

Robustness note:
    The cleaned C++ benchmark now quotes graph_label correctly, so normal CSV
    parsing works.  This script still includes a small repair path for older
    C++ CSV files generated before that fix.

Usage:
    python3 plot_benchmark_results_cpp20.py \
        --csv ./benchmark_results_cpp20.csv \
        --outdir ./plots_cpp20
"""

from __future__ import annotations

__author__ = "Hojjat Torabi Goudarzi"

import argparse
import csv
import re
from pathlib import Path
from typing import Iterable

import matplotlib.pyplot as plt
import pandas as pd


# -----------------------------------------------------------------------------
# Experiment names used by the C++ benchmark output.
# -----------------------------------------------------------------------------

EXP1 = "Experiment 1: changing number of nodes"
EXP2 = "Experiment 2: changing density ratio"
EXP3 = "Experiment 3: C++ priority queue comparison"
EXP4 = "Experiment 4: randomized dense stress graphs"


# -----------------------------------------------------------------------------
# C++ method names.
# -----------------------------------------------------------------------------

FAST = "FastHeapDict"
OLD_FAST = "FastIndexedHeap"  # accepted only for older CSVs, then normalized
DUP = "std_priority_queue_duplicates"
SET = "std_set_decrease_key"
MULTI = "std_multiset_duplicates"

KNOWN_METHODS = {FAST, OLD_FAST, DUP, SET, MULTI}

PRETTY = {
    FAST: "FastHeapDict",
    DUP: "std::priority_queue duplicates",
    SET: "std::set decrease-key",
    MULTI: "std::multiset duplicates",
}

# The color choices mirror the previous Python plotting style as closely as
# possible: our method is blue, the duplicate-entry baseline is orange, and the
# additional C++ tree-based alternatives use green/red.
COLOR = {
    FAST: "tab:blue",
    DUP: "tab:orange",
    SET: "tab:green",
    MULTI: "tab:red",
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


# -----------------------------------------------------------------------------
# General style helpers.
# -----------------------------------------------------------------------------

def style_axes(ax, *, grid_axis: str = "y") -> None:
    """Apply a consistent, paper-friendly axis style."""

    ax.set_axisbelow(True)
    ax.grid(True, axis=grid_axis, alpha=GRID_ALPHA, linewidth=0.8)
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)


def save_figure(fig, output: Path) -> Path:
    """Save one plot with consistent margins and resolution."""

    fig.tight_layout()
    fig.savefig(output, dpi=300, bbox_inches="tight")
    plt.close(fig)
    return output


# -----------------------------------------------------------------------------
# CSV loading and repair.
# -----------------------------------------------------------------------------

def _repair_row(header: list[str], row: list[str]) -> list[str]:
    """
    Repair one CSV row whose graph_label field was not quoted.

    The correct schema is:
        experiment, graph_label, trial, method, n, edges, ..., path

    But graph_label can contain commas, e.g.:
        seed=11, n=1500, density=0.250000

    Therefore csv.reader may return too many fields. We find the known method
    token, treat the field immediately before it as the trial number, and join
    everything between experiment and trial back into graph_label.
    """

    if len(row) == len(header):
        return row

    method_index = None
    for i, token in enumerate(row):
        if token in KNOWN_METHODS:
            method_index = i
            break

    if method_index is None or method_index < 3:
        raise ValueError(f"Cannot repair malformed CSV row: {row}")

    experiment = row[0]
    graph_label = ",".join(row[1:method_index - 1]).strip()
    trial = row[method_index - 1]
    method = row[method_index]
    tail = row[method_index + 1:]

    repaired = [experiment, graph_label, trial, method, *tail]

    if len(repaired) != len(header):
        raise ValueError(
            "CSV repair failed: "
            f"expected {len(header)} fields, got {len(repaired)} fields in row {row}"
        )

    return repaired


def load_results(csv_path: Path) -> pd.DataFrame:
    """
    Load the C++ benchmark CSV and normalize numeric columns.

    This loader is intentionally more robust than pandas.read_csv because the
    older C++ CSV files may contain unquoted graph_label commas.
    """

    with csv_path.open("r", encoding="utf-8-sig", newline="") as handle:
        reader = csv.reader(handle)
        header = next(reader)
        rows = [_repair_row(header, row) for row in reader if row]

    df = pd.DataFrame(rows, columns=header)

    # Normalize older CSVs produced before the final naming cleanup.
    if "method" in df.columns:
        df["method"] = df["method"].replace({OLD_FAST: FAST})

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

    required = {"experiment", "graph_label", "trial", "method", "seconds"}
    missing = required - set(df.columns)
    if missing:
        raise ValueError(f"Missing required columns: {sorted(missing)}")

    return df


# -----------------------------------------------------------------------------
# Data summaries.
# -----------------------------------------------------------------------------

def median_runtime_table(df: pd.DataFrame, experiment: str, index_column: str) -> pd.DataFrame:
    """Return a wide table of median seconds for one experiment."""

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


def stable_method_order(methods: Iterable[str]) -> list[str]:
    """Keep plots in a stable, paper-friendly order."""

    preferred = [FAST, DUP, SET, MULTI]
    present = list(methods)
    ordered = [method for method in preferred if method in present]
    ordered += [method for method in present if method not in ordered]
    return ordered


def seed_sort_key(label: object) -> object:
    """Sort graph labels such as 'seed=11, n=1500, density=0.25' by seed."""

    text = str(label)
    match = re.search(r"seed\s*=\s*(\d+)", text)
    if match:
        return int(match.group(1))
    return text


def short_seed_label(label: object) -> str:
    """Return a compact x-axis label for Experiment 4."""

    text = str(label)
    match = re.search(r"seed\s*=\s*(\d+)", text)
    if match:
        return f"seed={match.group(1)}"
    return text.split(",", 1)[0]


def experiment_4_table(df: pd.DataFrame) -> pd.DataFrame:
    """Return the median runtime table for Experiment 4 sorted by graph seed."""

    table = median_runtime_table(df, EXP4, "graph_label")
    return table.loc[sorted(table.index, key=seed_sort_key)]


# -----------------------------------------------------------------------------
# Experiment 1.
# -----------------------------------------------------------------------------

def plot_experiment_1(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 1: changing number of nodes.

    This reproduces the Python plot shape: median runtime as V increases at a
    fixed density ratio. For C++ we compare FastHeapDict against the standard
    duplicate-entry priority_queue baseline, matching the role of heapq duplicates
    in the Python experiment.
    """

    table = median_runtime_table(df, EXP1, "n")
    for method in (FAST, DUP):
        if method not in table.columns:
            raise ValueError(f"Experiment 1 is missing method {method!r}")

    speedup = table[DUP] / table[FAST]

    fig, ax = plt.subplots(figsize=(8.8, 5.4))
    ax.plot(
        table.index,
        table[FAST],
        marker="o",
        linewidth=2.2,
        color=COLOR[FAST],
        label=PRETTY[FAST],
    )
    ax.plot(
        table.index,
        table[DUP],
        marker="s",
        linewidth=2.2,
        color=COLOR[DUP],
        label=PRETTY[DUP],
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

    return save_figure(fig, outdir / "experiment_1_nodes_runtime_cpp20.png")


# -----------------------------------------------------------------------------
# Experiment 2.
# -----------------------------------------------------------------------------

def plot_experiment_2(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 2: changing density ratio.

    This reproduces the Python speedup plot. The horizontal break-even line is
    intentionally blue, following the requested paper-format adjustment from the
    previous Python plotting work.
    """

    table = median_runtime_table(df, EXP2, "requested_density_ratio")
    for method in (FAST, DUP):
        if method not in table.columns:
            raise ValueError(f"Experiment 2 is missing method {method!r}")

    speedup = table[DUP] / table[FAST]
    working = speedup[speedup > 1.0]
    smallest_working_density = working.index.min() if not working.empty else None

    fig, ax = plt.subplots(figsize=(8.8, 5.4))
    ax.plot(
        speedup.index,
        speedup.values,
        marker="o",
        linewidth=2.2,
        color=COLOR[FAST],
        label="std::priority_queue duplicates / FastHeapDict",
        zorder=3,
    )
    ax.axhline(
        1.0,
        linestyle="--",
        linewidth=1.4,
        color="tab:blue",
        alpha=0.70,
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
    ax.set_ylabel("Speedup over std::priority_queue duplicates")
    style_axes(ax, grid_axis="both")
    ax.legend(frameon=True)
    ax.margins(x=0.05, y=0.15)

    return save_figure(fig, outdir / "experiment_2_density_speedup_cpp20.png")


# -----------------------------------------------------------------------------
# Experiment 3.
# -----------------------------------------------------------------------------

def plot_experiment_3(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 3: C++ priority-queue implementation comparison.

    Unlike Experiments 1 and 2, this plot includes all C++ baselines:
    FastHeapDict, std::priority_queue duplicate entries, std::set decrease-key,
    and std::multiset duplicate entries.
    """

    sub = df[df["experiment"] == EXP3]
    if sub.empty:
        raise ValueError(f"No rows found for {EXP3!r}")

    med = sub.groupby("method")["seconds"].median()
    ordered_methods = stable_method_order(med.sort_values().index)
    med = med.loc[ordered_methods]
    fast_time = med.get(FAST)

    labels = [PRETTY.get(method, method) for method in med.index]
    colors = [COLOR.get(method, "tab:gray") for method in med.index]

    fig, ax = plt.subplots(figsize=(9.4, 5.4))
    bars = ax.bar(labels, med.values, color=colors, zorder=3)

    for bar, method, value in zip(bars, med.index, med.values):
        if fast_time and method != FAST:
            label = f"{value:.4f}s\n{value / fast_time:.2f}x slower"
        else:
            label = f"{value:.4f}s"
        ax.annotate(
            label,
            xy=(bar.get_x() + bar.get_width() / 2, value),
            xytext=(0, 5),
            textcoords="offset points",
            ha="center",
            va="bottom",
            fontsize=8,
        )

    ax.set_title("Experiment 3: Priority-queue implementation comparison")
    ax.set_xlabel("Priority queue implementation")
    ax.set_ylabel("Median runtime (seconds)")
    ax.set_ylim(0, med.max() * 1.22)
    style_axes(ax, grid_axis="y")
    ax.tick_params(axis="x", rotation=18)

    return save_figure(fig, outdir / "experiment_3_priority_queue_runtime_cpp20.png")


# -----------------------------------------------------------------------------
# Experiment 4.
# -----------------------------------------------------------------------------

def plot_experiment_4_speedup(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 4: speedup vs std::priority_queue duplicates across random graphs.

    This is the C++ analogue of the improved Python Experiment 4 speedup plot.
    All non-baseline methods are plotted relative to the duplicate-entry baseline.
    """

    table = experiment_4_table(df)
    if DUP not in table.columns:
        raise ValueError(f"Experiment 4 is missing method {DUP!r}")

    methods = [method for method in stable_method_order(table.columns) if method != DUP]
    labels = [short_seed_label(label) for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.24, 0.80 / max(1, len(methods)))
    start = -width * (len(methods) - 1) / 2

    fig, ax = plt.subplots(figsize=(9.4, 5.6))

    for index, method in enumerate(methods):
        speedup = table[DUP] / table[method]
        offset = start + index * width
        positions = [x + offset for x in x_positions]
        bars = ax.bar(
            positions,
            speedup.values,
            width=width,
            label=PRETTY.get(method, method),
            color=COLOR.get(method, "tab:gray"),
            zorder=3,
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

    ax.axhline(1.0, linestyle="--", linewidth=1.5, color="tab:blue", alpha=0.70, label="duplicate baseline")
    ax.set_title("Experiment 4: Speedup over std::priority_queue duplicates")
    ax.set_xlabel("Random graph seed")
    ax.set_ylabel("Speedup vs std::priority_queue duplicates")
    ax.set_xticks(x_positions)
    ax.set_xticklabels(labels)
    ymax = max((table[DUP] / table[method]).max() for method in methods)
    ax.set_ylim(0, max(1.05, ymax * 1.18))
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, frameon=True)

    return save_figure(fig, outdir / "experiment_4_randomized_graphs_speedup_cpp20.png")


def plot_experiment_4_runtime_by_method(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 4: median runtime by method for each randomized graph seed.

    This complements the speedup plot by showing the actual median running times.
    """

    table = experiment_4_table(df)
    methods = stable_method_order(table.columns)

    labels = [short_seed_label(label) for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.18, 0.80 / max(1, len(methods)))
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
            color=COLOR.get(method, "tab:gray"),
            zorder=3,
        )

        for bar, value in zip(bars, table[method].values):
            ax.annotate(
                f"{value:.4f}s",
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
    ax.set_ylim(0, table[methods].max().max() * 1.20)
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, title="Method", frameon=True)

    return save_figure(fig, outdir / "experiment_4_randomized_graphs_runtime_by_method_cpp20.png")


def plot_experiment_4_relative_to_fast(df: pd.DataFrame, outdir: Path) -> Path:
    """
    Experiment 4: median runtime relative to FastHeapDict.

    This makes the FastHeapDict baseline explicit and shows how much slower
    the C++ standard-library alternatives are across randomized graph seeds.
    """

    table = experiment_4_table(df)
    if FAST not in table.columns:
        raise ValueError(f"Experiment 4 is missing method {FAST!r}")

    methods = stable_method_order(table.columns)
    labels = [short_seed_label(label) for label in table.index]
    x_positions = list(range(len(labels)))
    width = min(0.18, 0.80 / max(1, len(methods)))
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
            color=COLOR.get(method, "tab:gray"),
            zorder=3,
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

    ax.axhline(1.0, linestyle="--", linewidth=1.5, color="tab:blue", alpha=0.70, label="FastHeapDict baseline")
    ax.set_title("Experiment 4: Runtime relative to FastHeapDict")
    ax.set_xlabel("Random graph seed")
    ax.set_ylabel("Time / FastHeapDict time")
    ax.set_xticks(x_positions)
    ax.set_xticklabels(labels)
    ax.set_ylim(0, (table[methods].max().max() / table[FAST].min()) * 1.10)
    style_axes(ax, grid_axis="y")
    ax.legend(ncols=2, frameon=True)

    return save_figure(fig, outdir / "experiment_4_randomized_graphs_relative_to_fast_cpp20.png")


# -----------------------------------------------------------------------------
# Summary table.
# -----------------------------------------------------------------------------

def write_summary_tables(df: pd.DataFrame, outdir: Path) -> Path:
    """Write compact median summaries used by the plots."""

    frames: list[pd.DataFrame] = []

    if not df[df["experiment"] == EXP1].empty:
        exp1 = median_runtime_table(df, EXP1, "n")
        exp1["speedup_duplicate_over_fast"] = exp1[DUP] / exp1[FAST]
        exp1.insert(0, "experiment", "Experiment 1")
        exp1.insert(1, "x_value", exp1.index)
        frames.append(exp1.reset_index(drop=True))

    if not df[df["experiment"] == EXP2].empty:
        exp2 = median_runtime_table(df, EXP2, "requested_density_ratio")
        exp2["speedup_duplicate_over_fast"] = exp2[DUP] / exp2[FAST]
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
        exp4["speedup_duplicate_over_fast"] = exp4[DUP] / exp4[FAST]
        for method in [column for column in exp4.columns if column != FAST]:
            exp4[f"time_vs_fast__{method}"] = exp4[method] / exp4[FAST]
        exp4.insert(0, "experiment", "Experiment 4")
        exp4.insert(1, "x_value", exp4.index)
        frames.append(exp4.reset_index(drop=True))

    if not frames:
        raise ValueError("No experiment data found in CSV")

    summary = pd.concat(frames, ignore_index=True, sort=False)
    output = outdir / "plot_summary_tables_cpp20.csv"
    summary.to_csv(output, index=False)
    return output


# -----------------------------------------------------------------------------
# Entrypoint.
# -----------------------------------------------------------------------------

def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--csv", required=True, help="Path to benchmark_results_cpp20.csv")
    parser.add_argument("--outdir", default="plots_cpp20", help="Directory where plots will be saved")
    args = parser.parse_args()

    csv_path = Path(args.csv)
    outdir = Path(args.outdir)
    outdir.mkdir(parents=True, exist_ok=True)

    df = load_results(csv_path)

    outputs: list[Path] = []

    if not df[df["experiment"] == EXP1].empty:
        outputs.append(plot_experiment_1(df, outdir))

    if not df[df["experiment"] == EXP2].empty:
        outputs.append(plot_experiment_2(df, outdir))

    if not df[df["experiment"] == EXP3].empty:
        outputs.append(plot_experiment_3(df, outdir))

    if not df[df["experiment"] == EXP4].empty:
        outputs.append(plot_experiment_4_speedup(df, outdir))
        outputs.append(plot_experiment_4_runtime_by_method(df, outdir))
        outputs.append(plot_experiment_4_relative_to_fast(df, outdir))

    outputs.append(write_summary_tables(df, outdir))

    print("Created files:")
    for output in outputs:
        print(f"  {output}")


if __name__ == "__main__":
    main()
