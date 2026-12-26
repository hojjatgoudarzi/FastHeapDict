# Author = Hojjat T. Goudarzi

from fastheapdict import CSRGraph, DynamicGraph, DenseLPAStar, INFINITY, dijkstra

# Rail corridor with immutable one-dimensional coordinates.
coordinates = [0, 2, 4, 7, 9, 11]
n = len(coordinates)
roads = {(0, 1): 2, (1, 2): 2, (2, 3): 3, (3, 4): 2, (4, 5): 2,
         (0, 2): 6, (1, 3): 7, (2, 5): 12, (3, 5): 6}
graph = DynamicGraph(n)
for (u, v), w in roads.items():
    graph.set_arc(u, v, w)

planner = DenseLPAStar(graph, 0, 5, coordinates=coordinates)
revisions = [
    [(2, 3, None)],
    [(1, 3, 5), (3, 5, 4)],
    [(3, 5, None), (4, 5, None), (2, 5, None)],  # Goal temporarily isolated.
    [(4, 5, 2), (2, 3, 3)],
]
history = []
for edits in [[]] + revisions:
    for u, v, w in edits:
        planner.set_arc(u, v, w)
        if w is None:
            roads.pop((u, v), None)
        else:
            roads[(u, v)] = w

    result = planner.repair()
    snapshot = CSRGraph(n, [(u, v, w) for (u, v), w in roads.items()])
    assert result.distance == dijkstra(snapshot, 0).distance[5]
    if result.reachable:
        assert sum(roads[a, b] for a, b in zip(result.path, result.path[1:])) == result.distance
    else:
        assert result.path == [] and result.distance == INFINITY
    assert planner.check_invariants()
    history.append(result.distance if result.reachable else None)

assert history[0] == 11 and history[3] is None and history[-1] == 11
print("Repaired costs (None = unreachable):", history)
