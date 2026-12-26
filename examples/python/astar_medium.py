# Author = Hojjat T. Goudarzi

from fastheapdict import Graph, astar

# Four-neighbor occupancy grid with unit movement costs.
width, height = 5, 4
blocked = {(1, 1), (2, 1), (3, 1)}
goal_xy = (4, 3)
graph = Graph(width * height)
for y in range(height):
    for x in range(width):
        if (x, y) in blocked:
            continue
        for nx, ny in [(x + 1, y), (x, y + 1)]:
            if nx < width and ny < height and (nx, ny) not in blocked:
                graph.add_edge(y * width + x, ny * width + nx, 1)

goal = goal_xy[1] * width + goal_xy[0]
heuristic = [abs(x - goal_xy[0]) + abs(y - goal_xy[1])
             for y in range(height) for x in range(width)]
result = astar(graph, 0, goal, heuristic)
route = [(v % width, v // width) for v in result.path]

assert result.reachable and result.distance == 7
assert not blocked.intersection(route)
print("Grid route:", route)
