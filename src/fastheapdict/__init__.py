# Author = Hojjat T. Goudarzi
"""
    Native indexed priority queues and graph algorithms.

"""

from ._core import (
    __version__,
    INFINITY,
    NO_VERTEX,
    IntFloatQueue,
    IntIntQueue,
    StringFloatQueue,
    StringIntQueue,
    DenseFloatQueue,
    DenseIntQueue,
    Graph,
    CSRGraph,
    DynamicGraph,
    PathResult,
    ShortestPaths,
    SpanningForest,
    LPAStar,
    DenseLPAStar,
    DStarLite,
    DenseDStarLite,
    dijkstra,
    prim,
    astar,
    load_dimacs,
    load_pbbs,
    to_dynamic,
)

_QUEUE_TYPES = {
    ("int", "float"): IntFloatQueue,
    ("int", "int"): IntIntQueue,
    ("str", "float"): StringFloatQueue,
    ("str", "int"): StringIntQueue,
}
_DENSE_TYPES = {"float": DenseFloatQueue, "int": DenseIntQueue}


def FastHeapDict(*, key_type="int", priority_type="float", capacity=0):
    """
        Construct a native hash-indexed min-priority queue.

        Use integer priorities for exact signed 64-bit comparisons.

    """
    try:
        queue_type = _QUEUE_TYPES[key_type, priority_type]
    except KeyError:
        raise ValueError("key_type must be 'int' or 'str'; priority_type must be 'int' or 'float'") from None
    return queue_type(capacity)


def DenseFastHeapDict(universe, *, priority_type="float", capacity=0):
    """
        Construct a native min-priority queue for keys in [0, universe).

    """
    try:
        queue_type = _DENSE_TYPES[priority_type]
    except KeyError:
        raise ValueError("priority_type must be 'int' or 'float'") from None
    return queue_type(universe, capacity)


__all__ = [
    "__version__", "INFINITY", "NO_VERTEX",
    "FastHeapDict", "DenseFastHeapDict",
    "IntFloatQueue", "IntIntQueue", "StringFloatQueue", "StringIntQueue",
    "DenseFloatQueue", "DenseIntQueue",
    "Graph", "CSRGraph", "DynamicGraph", "PathResult", "ShortestPaths", "SpanningForest",
    "LPAStar", "DenseLPAStar", "DStarLite", "DenseDStarLite",
    "dijkstra", "prim", "astar", "load_dimacs", "load_pbbs", "to_dynamic",
]
