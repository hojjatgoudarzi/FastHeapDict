# Author = Hojjat T. Goudarzi

from fastheapdict import CSRGraph, NO_VERTEX, prim

# Reuse existing links at zero marginal cost; choose a minimum spanning forest.
# Two districts cannot be connected by the available candidate links.
existing = [(0, 1, 0), (5, 6, 0)]
candidates = [(0, 2, 4), (1, 2, 2), (1, 3, 5), (2, 3, 1),
              (2, 4, 7), (3, 4, 3), (5, 7, 6), (6, 7, 2)]
edges = existing + candidates
graph = CSRGraph(8, edges, directed=False)
forest = prim(graph, access="dense")
weights = {tuple(sorted((u, v))): w for u, v, w in edges}

# Assign each vertex to the root of its selected tree.
districts = {}
new_links = []
for vertex, parent in enumerate(forest.parent):
    root = vertex
    while forest.parent[root] != NO_VERTEX:
        root = forest.parent[root]
    districts.setdefault(root, []).append(vertex)
    if parent != NO_VERTEX:
        cost = weights[tuple(sorted((vertex, parent)))]
        if cost > 0:
            new_links.append((parent, vertex, cost))

assert forest.components == 2
assert forest.total_weight == 8
assert sum(cost for _, _, cost in new_links) == forest.total_weight
assert sorted(map(len, districts.values())) == [3, 5]
print("Districts:", districts, "new links:", new_links)
