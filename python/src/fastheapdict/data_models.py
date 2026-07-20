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

from dataclasses import dataclass
from typing import Callable


@dataclass(frozen=True)
class Stats:
    updates: int
    pops: int
    duplicate_pops: int
    max_heap_size: int


@dataclass(frozen=True)
class MeasuredAnswer:
    answer: tuple[float, list[int]]
    seconds: float
    stats: Stats


@dataclass(frozen=True)
class GraphInfo:
    n: int
    edges: int
    max_edges: int
    requested_density_ratio: float
    actual_density_ratio: float
    alpha_e_over_v2: float
    last_improver: int
    active_sinks: int
    graph_seconds: float


@dataclass(frozen=True)
class MethodSpec:
    name: str
    function: Callable[[int, list[tuple[int, int, int]]], MeasuredAnswer]
