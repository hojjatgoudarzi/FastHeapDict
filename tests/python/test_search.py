# Author = Hojjat T. Goudarzi

import heapq
import random
from pathlib import Path

import fastheapdict as fhd
import pytest


def oracle(n, arcs, source):
    """
        Reference distances using duplicate-entry binary heap Dijkstra.

    """
    adj = [[] for _ in range(n)]
    for (u, v), w in arcs.items():
        adj[u].append((v, w))
    dist = [fhd.INFINITY] * n
    dist[source] = 0
    queue = [(0, source)]
    while queue:
        d, u = heapq.heappop(queue)
        if d != dist[u]:
            continue
        for v, w in adj[u]:
            if d + w < dist[v]:
                dist[v] = d + w
                heapq.heappush(queue, (dist[v], v))
    return dist


def check_path(result, arcs, source, goal, expected):
    assert result.distance == expected
    assert result.reachable == (expected != fhd.INFINITY)
    if result.reachable:
        assert result.path[0] == source and result.path[-1] == goal
        assert sum(arcs[u, v] for u, v in zip(result.path, result.path[1:])) == expected
    else:
        assert not result.path


@pytest.mark.parametrize("access", ["hash", "dense"])
def test_static_algorithms(access):
    graph = fhd.Graph(5)
    for u,v,w in [(0,1,2),(1,2,3),(0,2,9),(2,3,1)]:
        graph.add_edge(u,v,w)
    d = fhd.dijkstra(graph, 0, access=access)
    assert d.distance == [0, 2, 5, 6, fhd.INFINITY]
    p = fhd.prim(graph, access=access)
    assert p.total_weight == 6 and p.components == 2
    a = fhd.astar(graph, 0, 3, [4,3,1,0,0], access=access)
    assert (a.distance, a.path) == (6, [0,1,2,3])
    assert not fhd.astar(graph, 0, 4, access=access).reachable
    with pytest.raises(ValueError):
        fhd.astar(graph,0,3,[100,0,0,0,0],access=access)
    with pytest.raises(ValueError):
        fhd.prim(fhd.Graph(2, directed=True), access=access)
    with pytest.raises(IndexError):
        fhd.dijkstra(graph, 20, access=access)


@pytest.mark.parametrize("access", ["hash", "dense"])
def test_random_static(access):
    rng = random.Random(487)
    for n in range(2, 18):
        arcs = {(u, v): rng.randrange(0, 40) for u in range(n) for v in range(n)
                if u != v and rng.random() < 0.22}
        graph = fhd.CSRGraph(n, [(u,v,w) for (u,v),w in arcs.items()])
        for source in (0, n-1):
            ref = oracle(n, arcs, source)
            assert fhd.dijkstra(graph, source, access=access).distance == ref
            for goal in (0, n-1):
                check_path(fhd.astar(graph, source, goal, access=access), arcs, source, goal, ref[goal])


@pytest.mark.parametrize("planner_type, movable", [
    (fhd.LPAStar, False), (fhd.DenseLPAStar, False),
    (fhd.DStarLite, True), (fhd.DenseDStarLite, True),
])
@pytest.mark.parametrize("metric", [False, True])
def test_incremental_reference(planner_type, movable, metric):
    rng = random.Random(806)
    n, source, goal = 18, 0, 17
    coordinates = list(range(n)) if metric else []
    graph = fhd.DynamicGraph(n)
    arcs = {}
    for u in range(n):
        for v in range(n):
            if u != v and rng.random() < 0.23:
                w = abs(u-v) + rng.randrange(1, 19)
                graph.set_arc(u,v,w)
                arcs[u,v] = w
    planner = planner_type(graph, source, goal, coordinates)
    with pytest.raises(RuntimeError):
        planner.path()
    for i in range(85):
        ref = oracle(n, arcs, source)[goal]
        check_path(planner.repair(), arcs, source, goal, ref)
        assert planner.check_invariants()
        u,v = rng.sample(range(n),2)
        w = None if rng.random() < 0.35 else abs(u-v) + rng.randrange(1,19)
        planner.set_arc(u,v,w)
        if w is None:
            arcs.pop((u,v), None)
        else:
            arcs[u,v] = w
        if movable and i % 5 == 0:
            source = rng.randrange(n)
            planner.move_start(source)
    check_path(planner.repair(), arcs, source, goal, oracle(n,arcs,source)[goal])
    assert graph.check_invariants()


def test_graph_errors_and_loader(tmp_path):
    with pytest.raises(ValueError):
        fhd.dijkstra(fhd.Graph(1), 0, access="other")
    with pytest.raises(TypeError):
        fhd.Graph(3).add_edge(0,1,-1)
    dg = fhd.DynamicGraph(2)
    with pytest.raises(ValueError):
        dg.set_arc(0,1,0)
    with pytest.raises(ValueError):
        dg.set_arc(0,0,1)
    path = tmp_path / "tiny.gr"
    path.write_text("p sp 3 2\na 1 2 4\na 2 3 5\n")
    graph = fhd.load_dimacs(path)
    assert len(graph) == 3 and graph.arcs == 2
    assert fhd.dijkstra(graph,0).distance == [0,4,9]
    assert fhd.LPAStar(fhd.to_dynamic(graph),0,2).repair().distance == 9
