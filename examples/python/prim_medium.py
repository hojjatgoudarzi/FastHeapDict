# Author = Hojjat T. Goudarzi

from fastheapdict import Graph, NO_VERTEX, prim

# Minimum-cost cabling for a campus; building 5 is not connected.
graph = Graph(6)
links = [(0, 1, 4), (0, 2, 2), (1, 2, 1), (1, 3, 5),
         (2, 3, 8), (3, 4, 3), (2, 4, 10)]
for u, v, cost in links:
    graph.add_edge(u, v, cost)

forest = prim(graph)
weights = {tuple(sorted((u, v))): cost for u, v, cost in links}
selected = [(parent, v, weights[tuple(sorted((parent, v)))])
            for v, parent in enumerate(forest.parent) if parent != NO_VERTEX]

assert forest.total_weight == 11
assert forest.components == 2
assert len(selected) == 6 - forest.components
assert sum(w for _, _, w in selected) == forest.total_weight
print("Links:", selected, "total cost:", forest.total_weight)
