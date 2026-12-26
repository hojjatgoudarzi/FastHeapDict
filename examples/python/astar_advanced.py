# Author = Hojjat T. Goudarzi

from fastheapdict import CSRGraph, astar, dijkstra

# Directed terrain model: moving into a cell costs its terrain value.
terrain = [
    [1, 8, 8, 8, 1, 1],
    [1, 1, 1, 8, 1, 1],
    [1, 0, 1, 1, 1, 5],
    [1, 1, 1, 0, 1, 1],
    [4, 4, 1, 1, 1, 1],
]
height, width = len(terrain), len(terrain[0])
edges = []
for y, row in enumerate(terrain):
    for x, cost in enumerate(row):
        if not cost:
            continue
        for dx, dy in [(1, 0), (-1, 0), (0, 1), (0, -1)]:
            nx, ny = x + dx, y + dy
            if 0 <= nx < width and 0 <= ny < height and terrain[ny][nx]:
                edges.append((y * width + x, ny * width + nx, terrain[ny][nx]))

graph = CSRGraph(width * height, edges)
goal = width * height - 1
min_step = min(v for row in terrain for v in row if v > 0)
h = [min_step * (abs(width - 1 - x) + abs(height - 1 - y))
     for y in range(height) for x in range(width)]

result = astar(graph, 0, goal, h, access="dense")
reference = dijkstra(graph, 0, access="dense")
assert result.reachable and result.distance == reference.distance[goal]
route = [(v % width, v // width) for v in result.path]
assert sum(terrain[y][x] for x, y in route[1:]) == result.distance
print("Least-cost terrain route:", route, "cost:", result.distance)
