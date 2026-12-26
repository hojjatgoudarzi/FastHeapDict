# API reference

## Python queues

`FastHeapDict(key_type="int", priority_type="float", capacity=0)` is a factory for one of four native queue types. `DenseFastHeapDict(universe, priority_type="float", capacity=0)` is a factory for one of two native dense queue types. Both factories accept keyword options; the dense universe is positional or keyword. For type checks use the returned concrete class.

| Keys | Priority | Class |
|---|---|---|
| signed 64-bit integers | double | IntFloatQueue |
| signed 64-bit integers | signed 64-bit integers | IntIntQueue |
| UTF-8 strings | double | StringFloatQueue |
| UTF-8 strings | signed 64-bit integers | StringIntQueue |
| unsigned 32-bit dense IDs | double | DenseFloatQueue |
| unsigned 32-bit dense IDs | signed 64-bit integers | DenseIntQueue |

The 12 runnable intermediate and advanced tutorials in the project README cover all six topics, and their source files are under examples/python/.

The dense universe is fixed and allocates a position table. Every key must satisfy 0 <= key < universe; the native index limit also applies. Hash queues do not require a universe. C++ templates accept more key and priority types than these Python bindings. Python objects of arbitrary hashable types and custom Python comparator callbacks are not supported. Floating priorities reject NaN. Equal-priority order is unspecified. Use integer priorities when exact integer order matters, especially above 2**53.

| Operation | Contract |
|---|---|
| insert(k,p) | True if inserted; False if already present, without overwriting |
| insert_or_assign(k,p) | True if inserted; False if updated |
| update(k,p) | Update an existing key |
| decrease_key(k,p), increase_key(k,p) | Strict improvement or worsening respectively |
| erase(k) | True if removed, False if missing |
| contains(k), k in q | Membership |
| priority(k), q[k] | Priority; missing key raises KeyError |
| try_priority(k) | Priority or None |
| q[k] = p, del q[k] | Assign/insert; delete existing key |
| peek(), pop() | (key, priority); empty queue raises IndexError |
| try_peek(), try_pop() | Pair or None |
| reserve(n) | Reserve capacity, not logical size |
| clear() | Remove all entries, retain capacity |
| trim_capacity(n), shrink_to_fit(), trim_if_sparse() | Explicit capacity management |
| clear_and_release() | Clear and release shrinkable storage |
| len(q), bool(q) | Size and nonempty status |
| check_invariants() | Expensive diagnostic |
| vector_bytes | Heap/registry vector storage estimate, not process RSS |

Invalid priorities/order changes raise ValueError; missing updates/deletes raise KeyError. Wrong types and out-of-range numeric conversions can raise TypeError or OverflowError; out-of-domain dense IDs raise IndexError. Queue instances are not iterable dictionaries and are not thread-safe. Python calls hold the GIL. The C++ dense position table persists across clear and shrink.

## Python graphs

- `Graph(vertices, directed=False)`: mutable adjacency graph. `add_edge(u,v,weight)`, `neighbors(u)`, `len(graph)`, `directed`.
- `CSRGraph(vertices, edges, directed=True)`: immutable compressed sparse graph; edges are (u,v,weight) triples. `neighbors(u)`, `arcs`, `len(graph)`, `directed`. For undirected input list each edge once.
- `DynamicGraph(vertices)`: directed graph with strictly positive weights, no self-arcs, and one arc per ordered pair. `set_arc(u,v,weight)` adds/changes, `None` deletes. `cost(u,v)` returns a weight or None. `successors(u)`, `predecessors(u)`, `arcs`, `check_invariants()`.

Static graphs use nonnegative integer edge weights; all graph IDs are zero-based. Use integer unit conversion before construction for physical costs (e.g. integer milliseconds or millimeters). A static graph may contain parallel edges; for incremental search, each ordered vertex pair has one arc and its cost can be replaced. The native bound on each edge weight is (2**64 - 2) // max(1, vertex_count), preventing simple path and spanning forest overflow. Negative/fractional weights are unsupported. INF is reserved: `INFINITY = 2**64-1`, `NO_VERTEX = 2**32-1`.

| Function | Return |
|---|---|
| dijkstra(graph, source, access="hash") | ShortestPaths: distance, parent |
| prim(graph, access="hash") | SpanningForest: total_weight, components, parent |
| astar(graph, source, goal, heuristic=[], access="hash") | PathResult: distance, path, reachable |

Static algorithms accept Graph or CSRGraph. Set keyword-only access="dense" for the native dense queue. Prim requires an undirected graph and spans every component, including isolated vertices. A* requires a consistent integer heuristic vector with h(goal)=0; an omitted/empty vector uses zero. Heuristics are validated. Unreachable distances equal INFINITY; absent parents equal NO_VERTEX; an unreachable path is empty.

### Incremental search

```python
from fastheapdict import DynamicGraph, LPAStar, DStarLite

g = DynamicGraph(4)
g.set_arc(0, 1, 2)
g.set_arc(1, 3, 3)
g.set_arc(0, 2, 4)
g.set_arc(2, 3, 4)
planner = LPAStar(g, 0, 3)
assert planner.repair().distance == 5
planner.set_arc(1, 3, None)
assert planner.repair().distance == 8

robot = DStarLite(g, 0, 3)
assert robot.repair().distance == 5
robot.move_start(1)
assert robot.repair().distance == 3
```

Planners own an independent graph copy and their own native queue. Apply updates to the planner, not the original graph. LPAStar and DStarLite use hash queues; DenseLPAStar and DenseDStarLite use dense queues. All four support constructor (graph, source, goal, coordinates=[]), set_arc, repair, repair_distance, path, check_invariants, source, goal. Only D* Lite supports move_start. Call repair or repair_distance before retrieving path and after changes. The repair method returns PathResult and repair_distance returns the repaired integer cost (INFINITY if unreachable); path returns the current PathResult only after a successful repair. The coordinates option is not a general 2D or 3D callback, and changing coordinates or the fixed goal requires a new planner. Optional coordinates define an immutable one-dimensional integer metric; every arc must dominate its absolute coordinate difference. Invalid edits are rejected before mutation where the core supports validation. After an unexpected exception during mutation or repair, discard the planner. No concurrent mutation.

### File I/O

`load_dimacs(path)` reads a plain-text DIMACS distance graph (one-based file IDs become zero-based). `load_pbbs(path, vertices, scale)` reads the supported weighted PBBS edge-list format with exact fixed-point scaling. Both return CSRGraph; loader limits and accepted formats are implemented in the native graph_loaders.hpp. `to_dynamic(csr_graph)` requires compatible strictly positive, simple directed arcs. C++ also exposes coordinate and Moving AI helpers; Python does not yet wrap those functions. Data files are not bundled.

## Choosing a queue and graph representation

Use hashed FastHeapDict for a sparse key domain and DenseFastHeapDict when the number of possible integer IDs is known and the position-table allocation fits your memory budget. Both queue types use the same heap arity and mutable-queue interface; Python users cannot change the arity. In native C++ templates, the arity is configurable. For static graph algorithms, use Graph while constructing a graph incrementally and CSRGraph when the edge list is already known. Both static graph types support Dijkstra, Prim (undirected only), and A*. The separate DynamicGraph is required for incremental planners.

For Python graph results, `distance`, `parent` and `path` vectors are returned as Python lists. The native algorithms and priority queues run in C++; converting large graph inputs and result lists crosses the Python/native boundary and has its own memory and runtime cost. The GIL is not released by these bindings. Use separate instances and externally synchronize accesses where appropriate.

## C++20

Include `fastheapdict/fastheapdict.hpp` for the two default template aliases. Arity defaults to 8; hash policy defaults to linear probing. The default comparator is std::less. Dense keys use an unsigned integral type. Keep the polymorphic memory resource alive for the queue lifetime. The lower-level research/optimized aliases remain present for source provenance; they are not part of the documented stable release API.

Include `fastheapdict/search.hpp` to call the five algorithms without supplying a queue. Static convenience functions in fastheapdict::search accept WeightedGraph or CSRGraph, with optional Access::hash or Access::dense; the four planner aliases own both the graph and queue. The underlying fastheapdict::algorithms templates expose an explicit caller-owned queue for native research use; incremental queue lifetime and exclusivity are the caller's responsibility.
