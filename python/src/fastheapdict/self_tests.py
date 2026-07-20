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

from .dijkstra_algorithms import shortest_fast, shortest_heapq
from .fastheapdict import FastHeapDict


def verify_hashing_and_heap() -> None:

    """
        Small deterministic checks of the priority-queue design and hashing behavior.
    """
    class CountingKey:
        hashes = 0

        def __init__(self, value):
            self.value = value

        def __hash__(self):
            type(self).hashes += 1
            return hash(self.value)

        def __eq__(self, other):
            return isinstance(other, CountingKey) and self.value == other.value

    a = CountingKey("a")
    b = CountingKey("b")
    c = CountingKey("c")
    q = FastHeapDict()

    before = CountingKey.hashes
    q[a] = 30
    assert CountingKey.hashes - before == 1

    before = CountingKey.hashes
    q[b] = 20
    assert CountingKey.hashes - before == 1

    before = CountingKey.hashes
    q[c] = 10
    assert CountingKey.hashes - before == 1

    before = CountingKey.hashes
    q[a] = 5
    assert CountingKey.hashes - before == 1

    # Pop and all heap movement must perform zero key hashes.
    before = CountingKey.hashes
    assert q.popitem() == (a, 5)
    assert CountingKey.hashes == before

    before = CountingKey.hashes
    assert q.popitem() == (c, 10)
    assert CountingKey.hashes == before

    before = CountingKey.hashes
    assert q.popitem() == (b, 20)
    assert CountingKey.hashes == before


def verify_randomized_priority_queue(*, sequences: int = 100, operations: int = 200, seed: int = 20260617) -> None:

    """
        Reproducibly compare FastHeapDict with a simple dictionary reference.
    """
    rng = random.Random(seed)
    next_priority = 0

    for _ in range(sequences):
        q = FastHeapDict()
        reference = {}

        for _ in range(operations):
            if reference and rng.random() < 0.35:
                key, priority = q.popitem()
                expected_priority = min(reference.values())
                assert priority == expected_priority
                assert reference[key] == priority
                del reference[key]
            else:
                key = rng.randrange(50)
                next_priority += 1

                # Globally unique priorities avoid tie-order ambiguity.
                priority = rng.randrange(-1_000_000, 1_000_001) * 1_000_000 + next_priority
                q[key] = priority
                reference[key] = priority

            assert len(q) == len(reference)

        while reference:
            key, priority = q.popitem()
            expected_priority = min(reference.values())
            assert priority == expected_priority
            assert reference[key] == priority
            del reference[key]

        assert not q


def verify_randomized_dijkstra(*, graphs: int = 500, seed: int = 20260617) -> None:

    """
        Reproducibly compare both Dijkstra implementations on positive-weight graphs.

    """

    rng = random.Random(seed)

    # Each iteration constructs one small random graph with 2 to 18 vertices.
    # The default self-test checks 500 such graphs.
    for _ in range(graphs):
        n = rng.randint(2, 18)
        weights = {}

        # A chain guarantees that the target is reachable.
        for u in range(n - 1):
            weights[(u, u + 1)] = rng.randint(1, 100)

        # Add random undirected edges, keeping one positive weight per pair.
        for u in range(n):
            for v in range(u + 1, n):
                if (u, v) not in weights and rng.random() < 0.30:
                    weights[(u, v)] = rng.randint(1, 100)

        edge_list = [(u, v, w) for (u, v), w in weights.items()]
        answer_a = shortest_fast(n, edge_list, measure=True)
        answer_b = shortest_heapq(n, edge_list, measure=True)
        assert answer_a is not None and answer_b is not None

        # Compare distances rather than exact paths because multiple shortest
        # paths with the same total cost may exist
        assert answer_a.answer[0] == answer_b.answer[0]


def run_self_tests() -> None:

    """
        Run all deterministic, reproducible correctness checks.
    """
    verify_hashing_and_heap()
    verify_randomized_priority_queue()
    verify_randomized_dijkstra()
    print("Self-tests: PASS (hashing + 100 PQ sequences + 500 graphs)")
