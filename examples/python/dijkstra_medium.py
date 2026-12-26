# Author = Hojjat T. Goudarzi

from fastheapdict import Graph, INFINITY, NO_VERTEX, dijkstra

# Directed delivery roads: weights are travel minutes.
names = ["Depot", "A", "B", "C", "Customer", "Isolated"]
graph = Graph(len(names), directed=True)
for u, v, w in [
    (0, 1, 4), (0, 2, 2), (2, 1, 1), (1, 3, 5),
    (2, 3, 9), (3, 4, 3), (1, 4, 12),
]:
    graph.add_edge(u, v, w)

result = dijkstra(graph, 0)
target = 4
assert result.distance[target] == 11
assert result.distance[5] == INFINITY

path = []
if result.distance[target] != INFINITY:
    node = target
    while node != NO_VERTEX:
        path.append(names[node])
        node = result.parent[node]
    path.reverse()

assert path == ["Depot", "B", "A", "C", "Customer"]
print("Route:", " -> ".join(path), "minutes:", result.distance[target])
