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

from collections import defaultdict
from heapq import heappop, heappush
from time import perf_counter
from typing import Callable

from .data_models import MeasuredAnswer, Stats
from .fastheapdict import FastHeapDict

INFTY = float("inf")


def solution(v, back):

    # Kept in recursive form to preserve the reference implementation behavior.
    if v == 0:
        return [0]
    return solution(back[v], back).__iadd__([v])


# O((V+E) log V) ---- Dijkstra with a replaceable indexed priority queue.
def shortest_indexed(
                    n: int,
                    _edges: list[tuple[int, int, int]],
                    pq_factory: Callable[[], object],
                    *,
                    method_name: str,
                    measure: bool = False,
):

    """
        Dijkstra with a replaceable indexed priority queue.

        The algorithmic logic is shared across indexed-priority-queue backends; only the priority-queue factory is replaced. The timer starts after adjacency-list construction.
        
    """
    edges = defaultdict(list)
    for (u, v, cost) in _edges:
        edges[u].append((v, cost))
        edges[v].append((u, cost))

    # The timer is intentionally placed after
    # adjacency-list construction and immediately before the priority queue.
    t = perf_counter()

    # The priority queue factory is the only component changed between
    # FastHeapDict, pqdict, heapdict, and other indexed priority queues.
    h = pq_factory()

    # Keep source initialization consistent across compared implementations.
    # The original decrease-key version does not initialize best[0].
    h[0] = 0
    back = {}
    popped = set()
    pops = pushes = 0
    max_heap_size = 1
    best = defaultdict(lambda: INFTY)

    while h:
        v, d = h.popitem()
        pops += 1
        popped.add(v)
        if v == n - 1:
            elapsed = perf_counter() - t
            answer = (d, solution(v, back))
            stats = Stats(pushes, pops, 0, max_heap_size)
            if measure:
                return MeasuredAnswer(answer, elapsed, stats)
            print(
                f"{method_name}: time {elapsed:.2f} secs, V {n}, E {len(_edges)}, "
                f"updates {pushes}, pops {pops}"
            )
            return answer

        for (u, cost) in edges[v]:
            newd = d + cost
            if newd < best[u]:
                pushes += 1
                best[u] = newd
                h[u] = newd
                back[u] = v
                if len(h) > max_heap_size:
                    max_heap_size = len(h)

    return None


# Run indexed Dijkstra using the custom FastHeapDict.
def shortest_fast(n, _edges, *, measure=False):
    return shortest_indexed(n, _edges, FastHeapDict, method_name="FastHeapDict", measure=measure)


# O(E log E) ---- Dijkstra using duplicate heapq entries.
def shortest_heapq(n, _edges, *, measure=False):
    """
        Dijkstra using duplicate heapq entries.
        
    """
    edges = defaultdict(list)
    for (u, v, cost) in _edges:
        edges[u].append((v, cost))
        edges[v].append((u, cost))

    # Use the same timing boundary as the indexed implementation.
    t = perf_counter()

    h = [(0, 0)]
    best = defaultdict(lambda: INFTY)
    best[0] = 0
    popped = set()
    back = {}
    pushes = pops = dups = 0
    max_heap_size = 1

    while h:
        d, v = heappop(h)
        pops += 1
        if v not in popped:
            popped.add(v)
            if v == n - 1:
                elapsed = perf_counter() - t
                answer = (d, solution(v, back))
                stats = Stats(pushes, pops, dups, max_heap_size)
                if measure:
                    return MeasuredAnswer(answer, elapsed, stats)
                print(
                    f"heapq_duplicates: time {elapsed:.2f} secs, V {n}, E {len(_edges)}, "
                    f"updates {pushes}, pops {pops}, dups {dups}"
                )
                return answer

            for (u, cost) in edges[v]:
                newd = d + cost
                if newd < best[u]:
                    pushes += 1
                    best[u] = newd
                    back[u] = v
                    heappush(h, (newd, u))
                    if len(h) > max_heap_size:
                        max_heap_size = len(h)
        else:
            dups += 1

    return None
