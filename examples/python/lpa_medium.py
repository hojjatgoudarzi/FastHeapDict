# Author = Hojjat T. Goudarzi

from fastheapdict import DynamicGraph, LPAStar

# Persistent route between a fixed warehouse and customer.
graph = DynamicGraph(5)
for u, v, w in [(0, 1, 2), (1, 4, 3), (0, 2, 4), (2, 3, 2), (3, 4, 2)]:
    graph.set_arc(u, v, w)

planner = LPAStar(graph, 0, 4)
first = planner.repair()
assert first.distance == 5 and first.path == [0, 1, 4]

planner.set_arc(1, 4, 10)     # Traffic increases the travel cost.
second = planner.repair()
assert second.distance == 8 and second.path == [0, 2, 3, 4]

planner.set_arc(2, 3, None)    # Close the alternate road.
third = planner.repair()
assert third.distance == 12

planner.set_arc(1, 4, 3)      # Restore the original road.
assert planner.repair().distance == 5
assert planner.check_invariants()
print("Costs after successive edits:", first.distance, second.distance, third.distance, 5)
