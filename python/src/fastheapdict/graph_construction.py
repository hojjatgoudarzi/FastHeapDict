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

import random
from time import perf_counter

from .data_models import GraphInfo


def add_edge(edge_weights: dict[tuple[int, int], int], u: int, v: int, weight: int) -> None:

    """
        Store one undirected edge in canonical (min, max) order.
        Self-loops are ignored.
        
    """
    if u == v:
        return
    if u > v:
        u, v = v, u
    edge_weights[(u, v)] = weight


def construct_density_graph(
                            n: int,
                            density_ratio: float,
                            *,
                            seed: int = 20260619,
) -> tuple[list[tuple[int, int, int]], GraphInfo]:

    """
        Construct a deterministic dense graph with an adjustable density ratio.

        density_ratio is relative to the complete undirected graph:
            actual_density_ratio = E / (n * (n - 1) / 2)

        The construction keeps the improver/sink structure from the original
        benchmark, but uses only as many active sinks as needed for the requested
        density, then adds reproducible random high-weight filler edges.
        
    """


    # The stress-test construction needs enough vertices for the source,
    # multiple improvers, at least one active sink, and a separate target.
    # The density ratio must also be a valid fraction of the complete graph.
    if n < 8:
        raise ValueError("n must be at least 8")
    if not (0 < density_ratio <= 1):
        raise ValueError("density_ratio must be in (0, 1]")

    start = perf_counter()
    rng = random.Random(seed + 1009 * n + int(density_ratio * 1_000_000))

    max_edges = n * (n - 1) // 2

    # Target number of undirected edges for the requested density.
    # When density_ratio=1.0, this is the complete graph.
    # Smaller values produce dense but non-complete graphs.
    target_edges = max(1, min(max_edges, round(density_ratio * max_edges)))

    k = (n - 1) // 2
    target = n - 1
    total_sink_count = n - (k + 1)
    # Vertex 0 is the source. Vertices 1..k are improvers.
    # A subset of vertices k+1..n-1 are active sinks, and n-1 is the target.

    # Select enough active sinks to create repeated successful improvements
    # without exceeding the requested density. Each active sink needs one
    # source edge plus k improver edges.
    active_sinks = max(1, min(total_sink_count, (target_edges - k) // (k + 1)))
    active_sinks = int(active_sinks)

    if active_sinks >= total_sink_count:
        sinks = list(range(k + 1, n))
    elif active_sinks == 1:
        sinks = [target]
    else:
        sinks = list(range(k + 1, k + active_sinks)) + [target]

    # All filler edges receive large positive weights so they make the graph
    # dense but do not create unintended shorter paths or disturb Dijkstra's order.
    huge = 20 * n
    edge_weights: dict[tuple[int, int], int] = {}

    base = {}
    for index, v in enumerate(sinks):
        # Give the target a larger final distance than the non-target sinks.
        # This forces heapq to remove stale duplicate entries before the target
        # can be popped.
        if v == target:
            base[v] = 8 * k
        else:
            base[v] = 4 * k + index

    # Source to improvers.
    for u in range(1, k + 1):
        add_edge(edge_weights, 0, u, u)

    # Source to active sinks and improvers to active sinks.
    for v in sinks:
        add_edge(edge_weights, 0, v, base[v] + k + 1)
        for u in range(1, k + 1):
            # Path through u has cost base[v] + k - u, so every later
            # improver lowers the estimate and u=k yields base[v].
            add_edge(edge_weights, u, v, base[v] + k - 2 * u)

    if len(edge_weights) > target_edges:
        # This should not happen with the active_sinks formula, but keep the
        # error explicit if future parameters change.
        raise AssertionError("essential edge count exceeded requested density")

    # Add reproducible random high-weight filler edges until the requested
    # density is reached. These edges make the graph less artificial than a
    # complete graph, but their weights are too large to change the intended
    # shortest path.
    attempts = 0
    max_attempts = max(1000, 20 * target_edges)
    while len(edge_weights) < target_edges and attempts < max_attempts:
        u = rng.randrange(n)
        v = rng.randrange(n)
        attempts += 1
        if u == v:
            continue
        a, b = (u, v) if u < v else (v, u)
        if (a, b) not in edge_weights:
            edge_weights[(a, b)] = huge + rng.randrange(n)

    # For very high densities, finish deterministically if random sampling hits
    # too many already-used pairs.
    if len(edge_weights) < target_edges:
        for u in range(n):
            for v in range(u + 1, n):
                if len(edge_weights) >= target_edges:
                    break
                if (u, v) not in edge_weights:
                    edge_weights[(u, v)] = huge
            if len(edge_weights) >= target_edges:
                break

    edge_list = [(u, v, w) for (u, v), w in edge_weights.items()]
    graph_seconds = perf_counter() - start

    info = GraphInfo(
        n=n,
        edges=len(edge_list),
        max_edges=max_edges,
        requested_density_ratio=density_ratio,
        actual_density_ratio=len(edge_list) / max_edges,
        alpha_e_over_v2=len(edge_list) / (n * n),
        last_improver=k,
        active_sinks=len(sinks),
        graph_seconds=graph_seconds,
    )
    return edge_list, info




def construct_randomized_stress_graph(
                                    n: int,
                                    density_ratio: float,
                                    *,
                                    graph_seed: int,
                                    seed: int = 20260619,
) -> tuple[list[tuple[int, int, int]], GraphInfo]:

    """
        Construct a more randomized dense stress graph.

        This keeps the same general goal as the original stress construction:
        create many successful distance improvements so that decrease-key and
        duplicate-entry Dijkstra differ in a meaningful way. However, the active
        sinks, sink identities, sink base distances, and filler edges are
        randomized across graph seeds.

        The final shortest path is still known, so the benchmark can keep the
        same correctness check.

    """

    # The randomized construction still needs enough vertices for the source,
    # multiple improvers, at least one active sink, and a separate target.
    if n < 8:
        raise ValueError("n must be at least 8")
    if not (0 < density_ratio <= 1):
        raise ValueError("density_ratio must be in (0, 1]")

    start = perf_counter()
    rng = random.Random(seed + 7919 * graph_seed + 1009 * n + int(density_ratio * 1_000_000))

    max_edges = n * (n - 1) // 2
    target_edges = max(1, min(max_edges, round(density_ratio * max_edges)))

    k = (n - 1) // 2
    target = n - 1
    total_sink_count = n - (k + 1)

    # Choose a random number of active sinks, but keep it large enough to
    # create repeated improvements. The upper bound prevents the required
    # source/improver/sink edges from exceeding the requested density.
    max_active_sinks = max(1, min(total_sink_count, (target_edges - k) // (k + 1)))
    max_active_sinks = int(max_active_sinks)
    min_active_sinks = max(1, int(0.65 * max_active_sinks))
    active_sinks = rng.randint(min_active_sinks, max_active_sinks)

    non_target_candidates = list(range(k + 1, target))
    if active_sinks >= total_sink_count:
        sinks = list(range(k + 1, n))
    elif active_sinks == 1:
        sinks = [target]
    else:
        chosen = rng.sample(non_target_candidates, active_sinks - 1)
        sinks = chosen + [target]
        rng.shuffle(sinks)

    # Use the same source/improver backbone as the original stress test, but
    # randomize which sinks participate and their final base distances.
    huge = 20 * n
    edge_weights: dict[tuple[int, int], int] = {}

    base = {}
    non_target_sinks = [v for v in sinks if v != target]
    possible_bases = list(range(3 * k, 6 * k + max(2, len(non_target_sinks) + 2)))
    rng.shuffle(possible_bases)

    for index, v in enumerate(non_target_sinks):
        base[v] = possible_bases[index]

    # Keep the target farther away than the other active sinks. This makes the
    # duplicate-entry method process many stale sink entries before it stops.
    base[target] = 8 * k

    # Source to improvers.
    for u in range(1, k + 1):
        add_edge(edge_weights, 0, u, u)

    # Source to randomized active sinks and improvers to those sinks.
    for v in sinks:
        direct_extra = rng.randint(1, max(2, k // 8 + 1))
        add_edge(edge_weights, 0, v, base[v] + k + direct_extra)
        for u in range(1, k + 1):
            # Path through u has cost base[v] + k - u, so every later
            # improver lowers the estimate and u=k yields base[v].
            add_edge(edge_weights, u, v, base[v] + k - 2 * u)

    if len(edge_weights) > target_edges:
        # This should not happen with the active_sinks formula, but keep the
        # error explicit if future parameters change.
        raise AssertionError("essential edge count exceeded requested density")

    # Add random high-weight filler edges. These make each graph seed different
    # while preserving the intended shortest path structure.
    attempts = 0
    max_attempts = max(1000, 20 * target_edges)
    while len(edge_weights) < target_edges and attempts < max_attempts:
        u = rng.randrange(n)
        v = rng.randrange(n)
        attempts += 1
        if u == v:
            continue
        a, b = (u, v) if u < v else (v, u)
        if (a, b) not in edge_weights:
            edge_weights[(a, b)] = huge + rng.randrange(n)

    # For very high densities, finish deterministically if random sampling hits
    # too many already-used pairs.
    if len(edge_weights) < target_edges:
        for u in range(n):
            for v in range(u + 1, n):
                if len(edge_weights) >= target_edges:
                    break
                if (u, v) not in edge_weights:
                    edge_weights[(u, v)] = huge + rng.randrange(n)
            if len(edge_weights) >= target_edges:
                break

    edge_list = [(u, v, w) for (u, v), w in edge_weights.items()]
    graph_seconds = perf_counter() - start

    info = GraphInfo(
        n=n,
        edges=len(edge_list),
        max_edges=max_edges,
        requested_density_ratio=density_ratio,
        actual_density_ratio=len(edge_list) / max_edges,
        alpha_e_over_v2=len(edge_list) / (n * n),
        last_improver=k,
        active_sinks=len(sinks),
        graph_seconds=graph_seconds,
    )
    return edge_list, info


def expected_answer(info: GraphInfo) -> tuple[int, list[int]]:

    """
        Expected shortest path for the constructed stress graphs.
        
    """
    
    return 8 * info.last_improver, [0, info.last_improver, info.n - 1]
