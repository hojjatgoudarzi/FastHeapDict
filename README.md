# FastHeapDict

**Native C++20 indexed priority queues and graph search for Python and C++.**

FastHeapDict is a mutable min-priority queue with unique keys. It supports efficient priority changes, direct membership checks, removal by key, and minimum extraction without storing duplicate live entries. Version 2 includes five native graph algorithms, a typed CPython API, and a standalone header-only C++20 library.

- **Two indexing modes:** hash-indexed queues for sparse integer or string keys; dense queues for bounded integer IDs.
- **Mutable operations:** insert, decrease-key, increase-key, update, erase, peek, pop, and explicit capacity management.
- **Native graph algorithms:** Dijkstra, Prim (minimum spanning forest), A*, Lifelong Planning A* (LPA*), and D* Lite. Each uses FastHeapDict internally.
- **Python interface:** compiled extension via pybind11; no third-party Python runtime dependencies.

FastHeapDict 2.0.0 is a major API revision. Applications written for V1 may require changes.

## Installation

```bash
python -m pip install fastheapdict==2.0.0
```

The same package can be installed with `pip` in Conda, a virtual environment, or a standard Python environment. Conda is not required.

The wheel build matrix targets standard CPython 3.11–3.14 on Linux x86-64 and ARM64 (manylinux with glibc 2.28 or newer), Windows x86-64, and macOS Intel/Apple Silicon (macOS 14 or newer). A binary wheel does not require a local C++ compiler. If no compatible wheel is available, a source installation requires a C++20-capable compiler and CMake 3.20 or newer.

Check your installation:

```bash
python -c "import fastheapdict; print(fastheapdict.__version__)"
```

## Queue selection and operations

All Python queues are native min-priority queues. Use a hash-indexed queue if keys are sparse, negative, or strings. Use dense indexing when integer IDs occupy a known bounded universe. A dense universe allocates a position table, including unused IDs; select it only when that memory cost is appropriate.

| Constructor | Key type | Priority type |
|---|---|---|
| `FastHeapDict()` | signed 64-bit integer | double |
| `FastHeapDict(priority_type="int")` | signed 64-bit integer | signed 64-bit integer |
| `FastHeapDict(key_type="str")` | string | double |
| `FastHeapDict(key_type="str", priority_type="int")` | string | signed 64-bit integer |
| `DenseFastHeapDict(universe)` | integer ID in `[0, universe)` | double |
| `DenseFastHeapDict(universe, priority_type="int")` | integer ID in `[0, universe)` | signed 64-bit integer |

Integer priorities preserve exact ordering throughout the signed 64-bit range. Double priorities are appropriate for real-valued applications; large integral values above 2**53 may lose precision. NaN is rejected. The Python interface does not support arbitrary hashable objects or custom Python comparators. Equal-priority extraction order is unspecified.

| Method | Meaning |
|---|---|
| `insert(key, priority)` | Insert once; returns False for an existing key without replacing it. |
| `insert_or_assign(key, priority)` | Insert or replace. Returns True only for a new key. |
| `update(key, priority)` | Replace the priority of an existing key. |
| `decrease_key(key, priority)` | Strictly decrease an existing priority. |
| `increase_key(key, priority)` | Strictly increase an existing priority. |
| `erase(key)` | Remove a live key; returns False if absent. |
| `contains(key)`, `key in q` | Check membership. |
| `priority(key)`, `q[key]` | Get the priority; missing key raises KeyError. |
| `q[key] = p`, `del q[key]` | Assign/insert or delete a live key. |
| `peek()`, `pop()` | Get or remove a (key, priority) pair; empty queue raises IndexError. |
| `try_peek()`, `try_pop()`, `try_priority(key)` | Return None if empty or missing. |
| `len(q)`, `bool(q)` | Size and nonempty status. |
| `reserve(n)` | Reserve capacity, not live entries. |
| `clear()`, `clear_and_release()` | Remove all entries; the latter releases shrinkable storage. |
| `trim_capacity(n)`, `shrink_to_fit()`, `trim_if_sparse()` | Explicit storage management. |
| `check_invariants()`, `vector_bytes` | Diagnostics, not a process memory measurement. |

Missing updates/deletions raise KeyError; strict priority changes in the wrong direction raise ValueError. For a fixed heap arity, ordinary heap repairs traverse logarithmically many levels. Dense positions are direct-indexed. Hash indexing has expected constant-time lookup under appropriate hashing/load conditions, not a worst-case constant-time guarantee. Growth and explicit storage trimming can cost more. Queues are not thread-safe, and Python calls hold the GIL.

### Priority queue: intermediate — a mutable job scheduler

Change the order of scheduled jobs, cancel a job, and extract the remaining jobs without introducing stale duplicate entries.

```python
from fastheapdict import FastHeapDict

# Smaller priorities run first; each job has exactly one live entry.
jobs = FastHeapDict(key_type="str", priority_type="int", capacity=8)
jobs.insert("report", 30)
jobs.insert("database", 10)
jobs.insert("backup", 40)
jobs.insert("cleanup", 25)

jobs.decrease_key("report", 5)
jobs.increase_key("database", 20)
jobs.erase("cleanup")
jobs["backup"] = 35

assert jobs.peek() == ("report", 5)
assert jobs["database"] == 20
assert not jobs.insert("report", 99)   # No overwrite on duplicate insert.

completed = []
while jobs:
    completed.append(jobs.pop())

assert completed == [("report", 5), ("database", 20), ("backup", 35)]
assert jobs.try_pop() is None
print(completed)
```

### Priority queue: advanced — rescheduling device events

Use dense device IDs and exact 64-bit nanosecond timestamps. A processed device is reinserted only when its next event falls within the simulation horizon.

```python
from fastheapdict import DenseFastHeapDict

# Event timestamps in integer nanoseconds; avoid float rounding above 2**53.
epoch = 2**60
n_devices = 8
events = DenseFastHeapDict(n_devices, priority_type="int", capacity=n_devices)
delays = [17, 9, 23, 15, 28, 19, 31, 25]
periods = [10, 11, 14, 12, 13, 18, 16, 20]

for device, delay in enumerate(delays):
    events.insert(device, epoch + delay)

events.decrease_key(3, epoch + 4)  # Earlier wake-up.
events.increase_key(1, epoch + 12)
events.erase(6)                     # Cancel device 6.

deadline = epoch + 45
processed = []
while events and events.peek()[1] <= deadline:
    device, timestamp = events.pop()
    processed.append((device, timestamp - epoch))

    # Reinsert the same ID with its next deadline.
    next_time = timestamp + periods[device]
    if next_time <= deadline:
        events.insert(device, next_time)

assert processed[0] == (3, 4)
assert all(a[1] <= b[1] for a, b in zip(processed, processed[1:]))
assert all(device != 6 for device, _ in processed)
assert events.check_invariants()
events.clear_and_release()
assert len(events) == 0
print("Processed events:", processed)
```

## Graph models and algorithm selection

All vertices use zero-based integer IDs. Static graphs accept nonnegative integer edge costs; dynamic graphs require strictly positive integer costs.

| Model | Use |
|---|---|
| `Graph(vertices, directed=False)` | Mutable adjacency-list construction for static searches. |
| `CSRGraph(vertices, edges, directed=True)` | Immutable compact static graph from (u, v, cost) triples. |
| `DynamicGraph(vertices)` | Mutable directed graph for incremental planners; no self-arcs or parallel arcs. |

For undirected graphs, add each undirected edge once. For dynamic bidirectional travel, explicitly add both directed arcs. `set_arc(u, v, None)` removes a directed arc. Edge weights and heuristics are integer values; convert real-world costs to a consistent integer unit before construction. Do not use negative weights.

| Algorithm | Graph and goal | Result |
|---|---|---|
| `dijkstra(graph, source, access="hash")` | Directed or undirected static graph; one source | `distance` and `parent` vectors |
| `prim(graph, access="hash")` | Undirected static graph | `total_weight`, `components`, `parent` |
| `astar(graph, source, goal, heuristic=[], access="hash")` | Static graph with consistent heuristic | `distance`, `path`, `reachable` |
| `LPAStar(graph, source, goal, coordinates=[])` | Dynamic graph, fixed endpoints | Persistent incremental planner |
| `DStarLite(graph, source, goal, coordinates=[])` | Dynamic graph, movable start, fixed goal | Persistent incremental planner |

For static algorithms select `access="dense"` for the dense FastHeapDict queue. The incremental equivalents are `DenseLPAStar` and `DenseDStarLite`. A* accepts a consistent nonnegative integer heuristic vector with zero at the goal; omit it to use the zero heuristic. Graph search reserves `INFINITY = 2**64 - 1` for unreachable distances and `NO_VERTEX = 2**32 - 1` for missing parents. An unreachable point-to-point result has an empty path.

The native edge bound is `(2**64 - 2) // max(1, vertex_count)`. Dynamic edits must also respect the planner's optional one-dimensional metric: each arc cost must be at least the absolute difference between its endpoint coordinates. The planner validates this condition.

The following examples are self-contained and executable; the same source files are tested in the release suite.

### Dijkstra: intermediate — directed delivery routes

Compute all shortest distances from a depot and reconstruct the route to a customer. An isolated vertex remains unreachable.

```python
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
```

### Dijkstra: advanced — nearest warehouse assignment

A zero-cost virtual source connected to all warehouses turns a nearest-source problem into one Dijkstra run. CSRGraph keeps the static graph compact.

```python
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
```

### Prim: intermediate — a campus cable network

Build a minimum spanning forest, including an isolated building. Recover the selected edges from the parent vector.

```python
from fastheapdict import Graph, NO_VERTEX, prim

# Minimum-cost cabling for a campus; building 5 is not connected.
graph = Graph(6)
links = [(0, 1, 4), (0, 2, 2), (1, 2, 1), (1, 3, 5),
         (2, 3, 8), (3, 4, 3), (2, 4, 10)]
for u, v, cost in links:
    graph.add_edge(u, v, cost)

forest = prim(graph)
weights = {tuple(sorted((u, v))): cost for u, v, cost in links}
selected = [(parent, v, weights[tuple(sorted((parent, v)))])
            for v, parent in enumerate(forest.parent) if parent != NO_VERTEX]

assert forest.total_weight == 11
assert forest.components == 2
assert len(selected) == 6 - forest.components
assert sum(w for _, _, w in selected) == forest.total_weight
print("Links:", selected, "total cost:", forest.total_weight)
```

### Prim: advanced — network expansion with existing links

Represent existing links as zero marginal cost and compute the new minimum-cost cable plan for disconnected districts.

```python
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
```

### A*: intermediate — occupancy-grid pathfinding

Use a four-neighbor grid and Manhattan distance. Blocked cells have no incident movement edges.

```python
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
```

### A*: advanced — weighted terrain routing

Represent destination-cell travel costs as directed edges. Manhattan distance scaled by the minimum step cost is consistent; compare against Dijkstra for correctness.

```python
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
```

## Incremental planning

LPA* and D* Lite reuse internal search state as edge costs or connectivity change. Construct the planner once, make edits through its own `set_arc` method, and call `repair()` before using the current path. A planner owns a copy of the input graph, so later edits to the original graph do not modify it. D* Lite additionally supports `move_start(vertex)`; the goal remains fixed. An optional immutable coordinate list provides a one-dimensional consistent metric, or an empty list selects the zero heuristic. Reinitialize the planner if the goal or vertex universe changes. Do not access a planner concurrently; discard it after an unexpected error during mutation or repair.

### LPA*: intermediate — traffic-dependent route repair

Reuse a planner for changes in edge cost and connectivity between a fixed source and goal.

```python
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
```

### LPA*: advanced — rail corridor with repeated revisions

Use dense indexing and a consistent one-dimensional metric. Apply edge edits in batches and verify each repaired distance against a fresh static graph, including unreachable and recovered states.

```python
from fastheapdict import CSRGraph, DynamicGraph, DenseLPAStar, INFINITY, dijkstra

# Rail corridor with immutable one-dimensional coordinates.
coordinates = [0, 2, 4, 7, 9, 11]
n = len(coordinates)
roads = {(0, 1): 2, (1, 2): 2, (2, 3): 3, (3, 4): 2, (4, 5): 2,
         (0, 2): 6, (1, 3): 7, (2, 5): 12, (3, 5): 6}
graph = DynamicGraph(n)
for (u, v), w in roads.items():
    graph.set_arc(u, v, w)

planner = DenseLPAStar(graph, 0, 5, coordinates=coordinates)
revisions = [
    [(2, 3, None)],
    [(1, 3, 5), (3, 5, 4)],
    [(3, 5, None), (4, 5, None), (2, 5, None)],  # Goal temporarily isolated.
    [(4, 5, 2), (2, 3, 3)],
]
history = []
for edits in [[]] + revisions:
    for u, v, w in edits:
        planner.set_arc(u, v, w)
        if w is None:
            roads.pop((u, v), None)
        else:
            roads[(u, v)] = w

    result = planner.repair()
    snapshot = CSRGraph(n, [(u, v, w) for (u, v), w in roads.items()])
    assert result.distance == dijkstra(snapshot, 0).distance[5]
    if result.reachable:
        assert sum(roads[a, b] for a, b in zip(result.path, result.path[1:])) == result.distance
    else:
        assert result.path == [] and result.distance == INFINITY
    assert planner.check_invariants()
    history.append(result.distance if result.reachable else None)

assert history[0] == 11 and history[3] is None and history[-1] == 11
print("Repaired costs (None = unreachable):", history)
```

### D* Lite: intermediate — a moving robot and an obstruction

Move the start after the robot advances. Remove an obstructed directed edge and repair the path to the fixed goal.

```python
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
```

### D* Lite: advanced — navigation through a changing aisle network

Use a dense persistent planner, local obstacle updates, repeated movement, and fresh Dijkstra checks. The one-dimensional x-coordinate metric is consistent for these unit-cost edges.

```python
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
```

## File I/O

`load_dimacs(path)` loads a distance graph from plain-text DIMACS format, converting one-based file IDs into zero-based vertex IDs. `load_pbbs(path, vertices, scale)` loads the supported PBBS weighted edge-list format with exact fixed-point scaling. Both return a CSRGraph. `to_dynamic(graph)` converts a compatible CSRGraph to a directed dynamic graph; zero weights, self-arcs and parallel arcs are not suitable for the dynamic model.

## Native C++20

C++ users can include the library directly without a Python installation, pybind11, or Boost.

```cpp
#include <fastheapdict/fastheapdict.hpp>
#include <fastheapdict/search.hpp>

int main() {
    fastheapdict::FastHeapDict<int, int> queue;
    queue.insert(10, 12);
    queue.decrease_key(10, 3);

    fastheapdict::graph::WeightedGraph graph(3);
    graph.add_edge(0, 1, 2);
    graph.add_edge(1, 2, 3);
    auto paths = fastheapdict::search::dijkstra(graph, 0);
    return paths.distance[2] == 5 && queue.pop().second == 3 ? 0 : 1;
}
```

For CMake consumers, install the header-only library and use:

```cmake
find_package(FastHeapDict 2 CONFIG REQUIRED)
target_link_libraries(my_program PRIVATE FastHeapDict::fastheapdict)
```

## Documentation

- [Full API reference](https://github.com/hojjatgoudarzi/FastHeapDict/blob/v2.0.0/docs/API.md)
- [Examples and source files](https://github.com/hojjatgoudarzi/FastHeapDict/tree/v2.0.0/examples)
- [Build and release guide](https://github.com/hojjatgoudarzi/FastHeapDict/blob/v2.0.0/docs/BUILD_RELEASE.md)
- [Research provenance](https://github.com/hojjatgoudarzi/FastHeapDict/blob/v2.0.0/docs/REPRODUCIBILITY.md)
- [Changelog](https://github.com/hojjatgoudarzi/FastHeapDict/blob/v2.0.0/CHANGELOG.md)

## Research and citation

The V2 library uses the frozen C++20 native queue and graph algorithms evaluated in the FastHeapDict research project. The Python bindings do not constitute a separate implementation of the data structure. Native C++ experiment timings should not be interpreted as end-to-end Python speedups. See the repository's research provenance and citation metadata.

If the software is useful in your research, cite the corresponding version and paper. The repository includes `CITATION.cff`.

## License

MIT License. Copyright (c) 2026 Hojjat Torabi Goudarzi.
