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

import gc
import statistics
from collections import defaultdict
from typing import Callable, Optional

from .data_models import GraphInfo, MeasuredAnswer, MethodSpec
from .dijkstra_algorithms import shortest_fast, shortest_heapq, shortest_indexed
from .graph_construction import construct_density_graph, construct_randomized_stress_graph, expected_answer


def _call_without_gc(function, n, edge_list):

    # Collect first, then disable cyclic GC only during the timed call to
    # reduce timing noise. The previous GC state is restored afterward.
    gc.collect()
    was_enabled = gc.isenabled()
    gc.disable()
    try:
        return function(n, edge_list, measure=True)
    finally:
        if was_enabled:
            gc.enable()


def make_indexed_method(name: str, factory: Callable[[], object]) -> MethodSpec:
    def run(n, edge_list, *, measure=True):
        return shortest_indexed(n, edge_list, factory, method_name=name, measure=measure)
    return MethodSpec(name, run)


def available_priority_queue_methods() -> list[MethodSpec]:
    methods = [MethodSpec("FastHeapDict", shortest_fast)]

    try:
        from pqdict import pqdict  # type: ignore
        methods.append(make_indexed_method("pqdict", pqdict))
    except Exception as exc:
        print(f"pqdict unavailable: {exc}")

    try:
        from heapdict import heapdict  # type: ignore
        methods.append(make_indexed_method("heapdict", heapdict))
    except Exception as exc:
        print(f"heapdict unavailable: {exc}")

    # heapq_duplicates is the duplicate-entry non-decrease-key alternative.
    methods.append(MethodSpec("heapq_duplicates", shortest_heapq))
    return methods


def available_methods_for_experiment_3() -> list[MethodSpec]:
    return available_priority_queue_methods()


def available_methods_for_experiment_4() -> list[MethodSpec]:
    return available_priority_queue_methods()


def median(values: list[float]) -> float:
    return statistics.median(values)


def format_metric(value: Optional[float]) -> str:
    if value is None:
        return "n/a"
    return f"{value:.2f}x"


def print_method_result_line(
                            *,
                            prefix: str,
                            method_name: str,
                            median_seconds: float,
                            heapq_median: Optional[float],
                            fast_median: Optional[float],
                            status: Optional[str] = None,
) -> None:

    """
        Print one consistently formatted benchmark result line.

        speedup_vs_heapq uses the duplicate-entry heapq implementation as the
        baseline. time_vs_fast uses FastHeapDict as the baseline, so values
        larger than 1.00x mean the method is slower than FastHeapDict.

    """

    speedup_vs_heapq = None
    if heapq_median and median_seconds:
        speedup_vs_heapq = heapq_median / median_seconds

    time_vs_fast = None
    if fast_median and fast_median > 0:
        time_vs_fast = median_seconds / fast_median

    line = (
        f"{prefix}{method_name:16s} median={median_seconds:.6f} s, "
        f"speedup_vs_heapq={format_metric(speedup_vs_heapq)}, "
        f"time_vs_fast={format_metric(time_vs_fast)}"
    )
    if status is not None:
        line += f" -> {status}"
    print(line)


def run_methods_on_graph(
                        *,
                        experiment: str,
                        graph_label: str,
                        edge_list: list[tuple[int, int, int]],
                        info: GraphInfo,
                        methods: list[MethodSpec],
                        trials: int,
                        csv_rows: list[dict[str, object]],
) -> dict[str, MeasuredAnswer]:
    
    times: dict[str, list[float]] = {m.name: [] for m in methods}
    final: dict[str, MeasuredAnswer] = {}

    # The graph is constructed once and the same edge list is reused for
    # all methods and all trials in this experiment.
    for trial in range(1, trials + 1):

        # Rotate method order to reduce ordering, cache, and warm-up bias.
        rotated = methods[(trial - 1) % len(methods):] + methods[:(trial - 1) % len(methods)]

        for method in rotated:
            result = _call_without_gc(method.function, info.n, edge_list)
            assert result is not None

            # By construction, the optimal path is source -> last improver -> target.
            # Its total cost is 8 * last_improver.
            assert result.answer == expected_answer(info)
            times[method.name].append(result.seconds)
            final[method.name] = result

            csv_rows.append(
                {
                    "experiment": experiment,
                    "graph_label": graph_label,
                    "trial": trial,
                    "method": method.name,
                    "n": info.n,
                    "edges": info.edges,
                    "max_edges": info.max_edges,
                    "requested_density_ratio": f"{info.requested_density_ratio:.6f}",
                    "actual_density_ratio": f"{info.actual_density_ratio:.6f}",
                    "alpha_E_over_V2": f"{info.alpha_e_over_v2:.6f}",
                    "active_sinks": info.active_sinks,
                    "seconds": f"{result.seconds:.9f}",
                    "updates": result.stats.updates,
                    "pops": result.stats.pops,
                    "duplicate_pops": result.stats.duplicate_pops,
                    "max_heap_size": result.stats.max_heap_size,
                    "distance": result.answer[0],
                    "path": result.answer[1],
                }
            )

    print(f"\n{experiment} | {graph_label}")
    print(
        f"V={info.n:,}, E={info.edges:,}, density={info.actual_density_ratio:.4f} "
        f"of complete, alpha=E/V^2={info.alpha_e_over_v2:.4f}, "
        f"active_sinks={info.active_sinks:,}"
    )

    medians = {method.name: median(times[method.name]) for method in methods}
    heapq_median = medians.get("heapq_duplicates")
    fast_median = medians.get("FastHeapDict")

    for method in methods:
        print_method_result_line(
            prefix="  ",
            method_name=method.name,
            median_seconds=medians[method.name],
            heapq_median=heapq_median,
            fast_median=fast_median,
        )

    return final


def experiment_1_nodes(args, csv_rows):

    print("\n========== Experiment 1: Changing number of nodes ==========")
    print(f"Fixed density ratio: {args.node_density_ratio}")

    summaries = []
    methods = [MethodSpec("FastHeapDict", shortest_fast), MethodSpec("heapq_duplicates", shortest_heapq)]

    for n in args.node_values:
        edge_list, info = construct_density_graph(n, args.node_density_ratio, seed=args.seed)
        run_methods_on_graph(
            experiment="Experiment 1: changing number of nodes",
            graph_label=f"n={n}, density={args.node_density_ratio}",
            edge_list=edge_list,
            info=info,
            methods=methods,
            trials=args.trials,
            csv_rows=csv_rows,
        )
        summaries.append(info)

    return summaries


def experiment_2_density(args, csv_rows):

    print("\n========== Experiment 2: Changing density ratio ==========")
    print(f"Fixed n: {args.density_n}")

    methods = [MethodSpec("FastHeapDict", shortest_fast), MethodSpec("heapq_duplicates", shortest_heapq)]
    density_summaries = []

    for ratio in args.density_values:
        edge_list, info = construct_density_graph(args.density_n, ratio, seed=args.seed)
        before = len(csv_rows)
        run_methods_on_graph(
            experiment="Experiment 2: changing density ratio",
            graph_label=f"n={args.density_n}, density={ratio}",
            edge_list=edge_list,
            info=info,
            methods=methods,
            trials=args.trials,
            csv_rows=csv_rows,
        )

        # Use only the rows from the current density setting to compute
        # the median speedup and decide whether this density "works".
        rows = csv_rows[before:]
        fast_times = [float(r["seconds"]) for r in rows if r["method"] == "FastHeapDict"]
        dup_times = [float(r["seconds"]) for r in rows if r["method"] == "heapq_duplicates"]
        speedup = median(dup_times) / median(fast_times)
        works = speedup > args.works_threshold
        density_summaries.append((ratio, info.actual_density_ratio, info.alpha_e_over_v2, speedup, works))

    print("\nExperiment 2 summary:")
    for ratio, actual, alpha, speedup, works in density_summaries:
        status = "WORKS" if works else "not faster"
        print(
            f"  requested={ratio:.4f}, actual={actual:.4f}, alpha={alpha:.4f}, "
            f"speedup={speedup:.2f}x -> {status}"
        )

    working = [item for item in density_summaries if item[4]]
    if working:
        smallest = min(working, key=lambda item: item[1])
        print(
            f"Smallest tested density that works: requested={smallest[0]:.4f}, "
            f"actual={smallest[1]:.4f}, alpha={smallest[2]:.4f}, speedup={smallest[3]:.2f}x"
        )
        return smallest[0]

    print("No tested density passed the speedup threshold.")
    return None


def experiment_3_priority_queues(args, csv_rows, selected_density=None):

    print("\n========== Experiment 3: Priority queue comparison ==========")

    # Use the user-specified PQ-comparison density if provided.
    # Otherwise, use the smallest working density found in Experiment 2,
    # or fall back to the default.
    ratio = args.pq_density_ratio
    if ratio is None:
        ratio = selected_density if selected_density is not None else args.default_pq_density_ratio

    edge_list, info = construct_density_graph(args.pq_n, ratio, seed=args.seed)
    methods = available_methods_for_experiment_3()

    print("Methods included:")
    for method in methods:
        print(f"  - {method.name}")

    run_methods_on_graph(
        experiment="Experiment 3: priority queue comparison",
        graph_label=f"n={args.pq_n}, density={ratio}",
        edge_list=edge_list,
        info=info,
        methods=methods,
        trials=args.pq_trials,
        csv_rows=csv_rows,
    )




def experiment_4_random_graphs(args, csv_rows):

    """
        Run all available priority-queue methods on several randomized stress graphs.

        Each graph uses the same n and density ratio, but a different graph seed.
        The goal is to test whether the speedup remains stable across multiple
        randomized graph constructions.
    """

    print("\n========== Experiment 4: Randomized dense stress graphs ==========")
    print(f"Fixed n: {args.random_n}")
    print(f"Fixed density ratio: {args.random_density_ratio}")

    methods = available_methods_for_experiment_4()

    print("Methods included:")
    for method in methods:
        print(f"  - {method.name}")

    random_summaries = []

    for graph_seed in args.random_graph_seeds:
        edge_list, info = construct_randomized_stress_graph(
            args.random_n,
            args.random_density_ratio,
            graph_seed=graph_seed,
            seed=args.seed,
        )
        before = len(csv_rows)
        run_methods_on_graph(
            experiment="Experiment 4: randomized dense stress graphs",
            graph_label=f"seed={graph_seed}, n={args.random_n}, density={args.random_density_ratio}",
            edge_list=edge_list,
            info=info,
            methods=methods,
            trials=args.random_trials,
            csv_rows=csv_rows,
        )

        # Use only the rows from this graph seed to compute per-method medians.
        rows = csv_rows[before:]
        method_medians = {}
        for method in methods:
            method_times = [float(r["seconds"]) for r in rows if r["method"] == method.name]
            if method_times:
                method_medians[method.name] = median(method_times)
        baseline = method_medians.get("heapq_duplicates")
        random_summaries.append((graph_seed, info.active_sinks, method_medians, baseline))

    print("\nExperiment 4 summary:")
    for graph_seed, active_sinks, method_medians, baseline in random_summaries:
        print(f"  seed={graph_seed}, active_sinks={active_sinks:,}")
        fast_median = method_medians.get("FastHeapDict")
        for method in methods:
            if method.name not in method_medians:
                continue
            med = method_medians[method.name]
            if method.name == "heapq_duplicates":
                status = "heapq baseline"
            elif baseline:
                speedup = baseline / med
                status = "WORKS" if speedup > args.works_threshold else "not faster"
            else:
                status = None

            print_method_result_line(
                prefix="    ",
                method_name=method.name,
                median_seconds=med,
                heapq_median=baseline,
                fast_median=fast_median,
                status=status,
            )

    if random_summaries:
        speedups_by_method = defaultdict(list)
        time_vs_fast_by_method = defaultdict(list)

        for _, _, method_medians, baseline in random_summaries:
            fast_median = method_medians.get("FastHeapDict")
            for method in methods:
                if method.name not in method_medians:
                    continue
                med = method_medians[method.name]
                if baseline and med:
                    speedups_by_method[method.name].append(baseline / med)
                if fast_median and fast_median > 0:
                    time_vs_fast_by_method[method.name].append(med / fast_median)

        for method in methods:
            speedups = speedups_by_method.get(method.name)
            if speedups:
                print(
                    f"Median randomized-graph speedup_vs_heapq for {method.name}: "
                    f"{median(speedups):.2f}x across {len(speedups)} graph seeds"
                )

        for method in methods:
            ratios = time_vs_fast_by_method.get(method.name)
            if ratios:
                print(
                    f"Median randomized-graph time_vs_fast for {method.name}: "
                    f"{median(ratios):.2f}x across {len(ratios)} graph seeds"
                )

    return random_summaries
