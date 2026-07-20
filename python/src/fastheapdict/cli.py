"""
    FastHeapDict research benchmark suite.

    This module provides the implementation and reproducible experiments:

    Experiment 1: change the number of nodes.
    Experiment 2: change the density ratio.
    Experiment 3: compare FastHeapDict with alternative priority-queue implementations.
    Experiment 4: try more randomized dense stress-graph constructions.

"""

from __future__ import annotations

__author__ = "Hojjat Torabi Goudarzi"

import argparse
import csv
import platform
import sys
from pathlib import Path

from .benchmark_runner import experiment_1_nodes, experiment_2_density, experiment_3_priority_queues, experiment_4_random_graphs
from .self_tests import run_self_tests


def parse_int_list(raw: str) -> list[int]:
    return [int(x.strip()) for x in raw.split(",") if x.strip()]


def parse_float_list(raw: str) -> list[float]:
    return [float(x.strip()) for x in raw.split(",") if x.strip()]


def parse_args():
    parser = argparse.ArgumentParser(
        description="Run FastHeapDict correctness checks and reproducible benchmark experiments."
    )
    parser.add_argument("--experiments", default="all", help="Experiment set: all, 1, 2, 3, 4, or comma-separated values such as 1,2,3,4")
    parser.add_argument("--self-test", action="store_true", help="Run randomized correctness tests before benchmarks")
    parser.add_argument("--trials", type=int, default=3, help="Trials for Experiments 1 and 2")
    parser.add_argument("--pq-trials", type=int, default=5, help="Trials for Experiment 3")
    parser.add_argument("--seed", type=int, default=20260619, help="Base random seed")
    parser.add_argument("--csv", default="extended_benchmark_results.csv", help="CSV output path")

    parser.add_argument("--node-values", type=parse_int_list, default=parse_int_list("500, 1000, 1500, 2000, 2500, 3000"))
    parser.add_argument("--node-density-ratio", type=float, default=0.25)

    parser.add_argument("--density-n", type=int, default=1500)
    parser.add_argument(
        "--density-values",
        type=parse_float_list,
        default=parse_float_list("1.0,0.75,0.50,0.35,0.25,0.15,0.10,0.075,0.05,0.03"),
    )
    parser.add_argument("--works-threshold", type=float, default=1.0)

    parser.add_argument("--pq-n", type=int, default=1500)
    parser.add_argument("--pq-density-ratio", type=float, default=None)
    parser.add_argument("--default-pq-density-ratio", type=float, default=0.10)

    parser.add_argument("--random-n", type=int, default=1500)
    parser.add_argument("--random-density-ratio", type=float, default=0.25)
    parser.add_argument("--random-graph-seeds", type=parse_int_list, default=parse_int_list("11,22,33,44,55"))
    parser.add_argument("--random-trials", type=int, default=3, help="Trials for Experiment 4")

    args = parser.parse_args()

    if args.experiments != "all":
        selected = args.experiments.split(",")
        valid = {"1", "2", "3", "4"}
        if any(item not in valid for item in selected) or len(set(selected)) != len(selected):
            parser.error("--experiments must be all or a comma-separated subset of 1,2,3,4")

    for n in list(args.node_values) + [args.density_n, args.pq_n, args.random_n]:
        if n < 8:
            parser.error("all n values must be at least 8")
    for ratio in list(args.density_values) + [args.node_density_ratio, args.default_pq_density_ratio, args.random_density_ratio]:
        if not (0 < ratio <= 1):
            parser.error("all density ratios must be in (0, 1]")
    if args.pq_density_ratio is not None and not (0 < args.pq_density_ratio <= 1):
        parser.error("--pq-density-ratio must be in (0, 1]")
    if args.trials < 1 or args.pq_trials < 1 or args.random_trials < 1:
        parser.error("trial counts must be at least 1")
    if not args.random_graph_seeds:
        parser.error("--random-graph-seeds must contain at least one seed")

    return args


def main():
    args = parse_args()

    print(f"Python:   {sys.version.split()[0]}")
    print(f"Platform: {platform.platform()}")
    print("CSV:", args.csv)

    if args.self_test:
        run_self_tests()

    csv_rows: list[dict[str, object]] = []
    selected_density = None

    selected = args.experiments.split(",")
    run_all = args.experiments == "all"

    if run_all or "1" in selected:
        experiment_1_nodes(args, csv_rows)

    if run_all or "2" in selected:
        selected_density = experiment_2_density(args, csv_rows)

    if run_all or "3" in selected:
        experiment_3_priority_queues(args, csv_rows, selected_density)

    if run_all or "4" in selected:
        experiment_4_random_graphs(args, csv_rows)

    if csv_rows:
        csv_path = Path(args.csv)
        csv_path.parent.mkdir(parents=True, exist_ok=True)
        with csv_path.open("w", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=list(csv_rows[0].keys()))
            writer.writeheader()
            writer.writerows(csv_rows)
        print(f"\nCSV written to: {csv_path}")
