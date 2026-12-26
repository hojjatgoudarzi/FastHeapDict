# Author = Hojjat T. Goudarzi

from fastheapdict import CSRGraph, INFINITY, dijkstra

# Assign each customer to its nearest warehouse using a virtual source.
# Vertices 0 and 1 are warehouses; vertices 2 through 6 are customers.
n = 7
warehouses = (0, 1)
source = n
roads = [
    (0, 2, 3), (0, 3, 7), (1, 3, 2), (1, 4, 5),
    (2, 4, 2), (2, 3, 4), (3, 5, 2), (4, 5, 3), (4, 6, 1),
]
edges = roads + [(source, w, 0) for w in warehouses]
graph = CSRGraph(n + 1, edges, directed=True)
result = dijkstra(graph, source, access="dense")

assignments = {}
for customer in range(2, n):
    if result.distance[customer] == INFINITY:
        assignments[customer] = None
        continue

    route = [customer]
    while result.parent[route[-1]] != source:
        route.append(result.parent[route[-1]])
    warehouse = route[-1]
    assert warehouse in warehouses
    assignments[customer] = (warehouse, result.distance[customer], route[::-1])

assert assignments[2] == (0, 3, [0, 2])
assert assignments[3] == (1, 2, [1, 3])
assert assignments[5] == (1, 4, [1, 3, 5])
assert assignments[6][1] == 6
print("Nearest warehouses:", assignments)
