# Author = Hojjat T. Goudarzi

from fastheapdict import FastHeapDict, Graph, astar, dijkstra, prim, DynamicGraph, LPAStar, DStarLite

q = FastHeapDict(key_type="str", priority_type="int")
q.insert("sample", 8)
q.decrease_key("sample", 2)
print(q.pop())

g = Graph(4)
for u, v, w in [(0, 1, 2), (1, 3, 3), (0, 2, 4), (2, 3, 4)]:
    g.add_edge(u, v, w)
print(dijkstra(g, 0, access="dense").distance)
print(prim(g).total_weight)
print(astar(g, 0, 3, [2, 1, 1, 0]).path)

dynamic = DynamicGraph(4)
for u, v, w in [(0, 1, 2), (1, 3, 3), (0, 2, 4), (2, 3, 4)]:
    dynamic.set_arc(u, v, w)
lpa = LPAStar(dynamic, 0, 3)
print(lpa.repair().path)
lpa.set_arc(1, 3, None)
print(lpa.repair().path)

dstar = DStarLite(dynamic, 0, 3)
print(dstar.repair().path)
dstar.move_start(1)
print(dstar.repair().path)
