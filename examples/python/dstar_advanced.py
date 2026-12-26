# Author = Hojjat T. Goudarzi

from fastheapdict import CSRGraph, DynamicGraph, DenseDStarLite, dijkstra

# A robot drives through a changing two-dimensional aisle network.
# The planner uses an immutable 1D metric (x coordinate), not a 2D heuristic.
width, height = 5, 3
n = width * height
coordinates = [v % width for v in range(n)]
roads = {}
graph = DynamicGraph(n)
for y in range(height):
    for x in range(width):
        u = y * width + x
        for dx, dy in [(1, 0), (-1, 0), (0, 1), (0, -1)]:
            nx, ny = x + dx, y + dy
            if 0 <= nx < width and 0 <= ny < height:
                v = ny * width + nx
                roads[(u, v)] = 1
                graph.set_arc(u, v, 1)

goal = 14
planner = DenseDStarLite(graph, 0, goal, coordinates=coordinates)
visited = [0]
for step in range(2 * n):
    if step == 1:
        for u, v in [(1, 2), (2, 1), (6, 7), (7, 6)]:
            planner.set_arc(u, v, None)
            roads.pop((u, v))
    if step == 3:
        planner.set_arc(6, 7, 1)
        roads[(6, 7)] = 1

    result = planner.repair()
    snapshot = CSRGraph(n, [(u, v, w) for (u, v), w in roads.items()])
    assert result.distance == dijkstra(snapshot, planner.source).distance[goal]
    assert planner.check_invariants()
    if not result.reachable or planner.source == goal:
        break

    next_vertex = result.path[1]
    assert (planner.source, next_vertex) in roads
    planner.move_start(next_vertex)
    visited.append(next_vertex)

assert visited[-1] == goal
print("Driven route:", visited)
