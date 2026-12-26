# Author = Hojjat T. Goudarzi

from fastheapdict import DynamicGraph, DStarLite

# Robot travels toward a fixed goal while its starting position moves.
graph = DynamicGraph(5)
for u, v, w in [(0, 1, 2), (1, 4, 2), (1, 2, 2), (2, 3, 2), (3, 4, 2)]:
    graph.set_arc(u, v, w)

planner = DStarLite(graph, 0, 4)
assert planner.repair().path == [0, 1, 4]

planner.move_start(1)         # Robot has reached vertex 1.
planner.set_arc(1, 4, None)    # A newly discovered obstruction.
detour = planner.repair()
assert detour.path == [1, 2, 3, 4] and detour.distance == 6

planner.move_start(2)
assert planner.repair().distance == 4
planner.move_start(4)
arrived = planner.repair()
assert arrived.distance == 0 and arrived.path == [4]
print("Detour:", detour.path)
