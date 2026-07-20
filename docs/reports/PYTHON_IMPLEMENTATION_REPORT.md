# FastHeapDict Research Project
## Low-Hashing Heap+Hash Priority Queue for Dijkstra

**Author:** `Hojjat Torabi Goudarzi`

## 1. Project goal

The standard textbook version of Dijkstra's algorithm uses a priority queue with
decrease-key. In practice, a simpler alternative is often used: whenever a
distance improves, a new entry is pushed into a normal heap, and stale duplicate
entries are ignored when they are later popped.

The purpose of this project is to implement a heap+hash priority queue with
decrease-key while avoiding the repeated hashing overhead that can make indexed
priority queues slow. The implementation is used inside the standard the reference implementation
Dijkstra framework and compared with the duplicate-entry the reference implementation alternative.

After the first submission, four additional experiments were added:

   1. change the number of nodes;
   2. change the graph density and identify the smallest tested density where the
      custom priority queue is still faster;
   3. compare `FastHeapDict` with the runnable alternative priority-queue implementations:
      `heapq` duplicates, `pqdict`, and `heapdict`;
   4. use a more randomized dense graph construction across multiple graph seeds
      to show that the result is not limited to one very specific graph.

## 2. Repository files

- `python/src/fastheapdict/` — installable implementation and benchmark modules.
- `python/tests/` — pytest-based unit tests.
- `python/examples/` — basic library usage.
- `benchmarks/python/csv/` — canonical CSV data and captured console output.
- `benchmarks/python/scripts/` — benchmark wrapper and plotting script.
- `benchmarks/python/plots/` — generated plots and summary tables.

## 3. Running the extended experiment

The authoritative and tested commands are maintained in `docs/RUNNING_BENCHMARKS.md`. From the repository root, after installing `python/` with the benchmark extra, the complete suite is run with `python -m fastheapdict` and the documented experiment arguments.

The reference benchmark run used:

- Python: `3.12.13`
- Platform: `Linux-7.0.12-201.fc44.x86_64-x86_64-with-glibc2.43`
- random seed: `20260619`
- Experiments 1 and 2 trials: `3`
- Experiment 3 trials: `5`
- Experiment 3 density ratio: `0.10`
- Experiment 4 graph seeds: `11, 22, 33, 44, 55`
- Experiment 4 trials per seed: `3`
- Experiment 4 graph size: `n = 1500`
- Experiment 4 density ratio: `0.25`

The self-tests passed before benchmarking: hashing validation, 100 randomized priority-queue sequences, and 500 randomized Dijkstra graph comparisons.

## 4. Relationship to the reference Dijkstra implementations

The project keeps the two main shortest-path styles from the reference implementation:

   - the standard indexed-priority-queue version with decrease-key behavior;
   - the `heapq` duplicate-entry version.

In the extended code, the indexed version is implemented as `shortest_indexed`.
It accepts a priority-queue factory, so the same Dijkstra logic can be run
with `FastHeapDict`, `pqdict`, or `heapdict`. This makes Experiment 3 a direct
priority-queue substitution experiment.

The timer is placed after adjacency-list construction and immediately before
priority-queue processing begins, matching the timing location in the reference implementation. The relaxation logic, backpointers, target stopping condition, and
recursive path reconstruction remain consistent with the reference implementation.

## 5. FastHeapDict design

The implementation follows the three-part design defined by the design specification:

   1. `_slot`: a dictionary mapping each key to a permanent slot number;
   2. `_pos`: a growing list mapping each slot to the key's current heap index;
   3. `_heap`: a binary min-heap storing entries of the form `[priority, key, slot]`.

A key receives one permanent slot when it is first inserted. Entries are never
removed from `_slot` or `_pos`. When a key is popped, its position is changed
to `-1`; if the key is inserted again later, the same slot is reused.

Each set or update performs one `_slot.setdefault(...)` access. The hashing
test confirms one key-hash call per set/update on the reference Python environment. Every heap entry already stores its integer slot, so `_bubble_up`,
`_bubble_down`, and `popitem` update `_pos` by list indexing and do not access
`_slot`. Therefore, heap movement performs no repeated key hashing.

The hole method is used for both bubbling operations. Instead of swapping two
entries at every step, an entry is held temporarily while parent or child
entries are moved into the open position. This reduces assignments while
keeping `_pos` synchronized with `_heap`.

## 6. Time and space complexity

With `FastHeapDict`, the priority queue contains at most one live entry per
vertex. Insertions, priority updates, and minimum removals take `O(log V)` time,
while the dictionary access used to locate a key takes expected `O(1)` time.
Therefore, the standard Dijkstra implementation runs in:

`O((V + E) log V)`

The `_slot`, `_pos`, and `_heap` structures each contain at most `O(V)` entries
during Dijkstra, so the priority queue uses `O(V)` auxiliary space. Including
the adjacency list, the total space complexity is `O(V + E)`.

In the `heapq` duplicate-entry alternative, every successful distance
improvement may insert a new heap entry. In the worst case, the heap can
contain `O(E)` entries and perform `O(E)` pushes and pops, giving:

`O(E log E)` time and `O(E)` auxiliary priority-queue space.

For dense graphs where `E = alpha V^2`, both methods have dense-graph running
times dominated by the number of edges. The measured benefit of `FastHeapDict`
comes from practical overhead: it keeps a much smaller heap, avoids stale
duplicate pops, and performs no repeated key hashing during heap movement.

## 7. Constructed adjustable-density graphs

The benchmark graphs are deterministic after fixing the seed, undirected,
positively weighted, and use an adjustable density ratio. If the density ratio
is `1.0`, the graph is complete. For smaller density ratios, the graph is dense
but not complete.

The density ratio is measured relative to the complete undirected graph:

`density ratio = E / (V * (V - 1) / 2)`

The report also records:

`alpha = E / V^2`

This corresponds to the form `E = alpha V^2`.

The graph used in Experiments 1, 2, and 3 keeps the same improver/sink
stress-test idea from the original submission:

   - vertex `0`: source;
   - vertices `1..k`: improvers, where `k = (n - 1) // 2`;
   - a subset of vertices `k+1..n-1`: active sinks;
   - vertex `n-1`: target.

Each later improver gives every active sink a strictly better tentative
distance. For an improver `u` and sink `v`, the path through `u` has total cost:

`base[v] + k - u`

As `u` increases, this value decreases. The decrease-key implementation updates
one live heap entry for each sink. The duplicate-entry implementation instead
pushes a new tuple after every successful improvement, leaving the older tuples
in the heap.

The target is assigned a larger final distance than the non-target sinks. This
forces the duplicate-entry version to remove many stale sink entries before it
can pop the target and stop. Additional filler edges are added with large
positive weights until the requested density is reached. These filler edges
make the graph non-complete for smaller density ratios, but their weights are
too large to change the intended shortest path.

For Experiment 4, I used a more randomized dense stress-graph construction.
The purpose was to keep the workload relevant to decrease-key Dijkstra while
making the graph less tied to one fixed hand-designed instance. Across multiple
graph seeds, the active sink set, the number of active sinks, the sink ordering,
some base distances, and the high-weight filler edges vary. This keeps the
graphs reproducible but makes the test more versatile than using only one
specific graph.

## 8. Correctness and reproducibility checks

Before the benchmark, the program performs several checks:

   - a direct hashing test using keys that count calls to `__hash__`;
   - 100 randomized priority-queue sequences, each compared with a dictionary
   reference implementation;
   - 500 seeded random positive-weight graphs with 2 to 18 vertices, comparing
   the shortest distance returned by the decrease-key and duplicate-entry
   Dijkstra implementations;
   - equality checks against each constructed graph's expected answer.

The random tests use fixed seeds, so the same tests can be reproduced.

The reference benchmark run reported:

- `Self-tests: PASS (hashing + 100 PQ sequences + 500 graphs)`

## 9. Benchmark method

Each graph is built once and the same edge list is reused for all methods and
all trials inside that experiment. Adjacency-list construction is not included
in the timed Dijkstra region because the timer starts after adjacency-list
construction, as in the reference implementation.

To reduce measurement bias:

   - cyclic garbage collection is disabled only during each timed call and then
     restored;
   - method order is rotated between trials;
   - each comparison uses the median execution time;
   - all methods are checked against the expected shortest path.

For the two-method experiments, speedup is computed as:

`heapq duplicate-entry median time / FastHeapDict median time`

For the multi-method experiments, the `speedup vs heapq duplicates` value uses
`heapq_duplicates` as the baseline:

`heapq duplicate-entry median time / method median time`

A value greater than `1.00x` means that the method is faster than
`heapq_duplicates`. The `time / FastHeapDict time` value uses `FastHeapDict` as
the baseline; values greater than `1.00x` mean that the method is slower than
`FastHeapDict`.


## 10. Experiment 1: changing the number of nodes

Experiment 1 keeps the density ratio fixed at `0.25` and changes the number of
vertices. This isolates the effect of increasing graph size.

+-------+-----------+---------+---------------+------------------+----------------------+---------+
| n     | Edges     | Density | alpha = E/V^2 | FastHeapDict (s) | heapq duplicates (s) | Speedup |
+-------+-----------+---------+---------------+------------------+----------------------+---------+
| 500   | 31,188    | 0.2500  | 0.1248        | 0.011012         | 0.017174             | 1.56x   |
| 1,000 | 124,875   | 0.2500  | 0.1249        | 0.050831         | 0.087618             | 1.72x   |
| 1,500 | 281,062   | 0.2500  | 0.1249        | 0.123136         | 0.225713             | 1.83x   |
| 2,000 | 499,750   | 0.2500  | 0.1249        | 0.219494         | 0.439641             | 2.00x   |
| 2,500 | 780,938   | 0.2500  | 0.1250        | 0.353779         | 0.754767             | 2.13x   |
| 3,000 | 1,124,625 | 0.2500  | 0.1250        | 0.514629         | 1.162547             | 2.26x   |
+-------+-----------+---------+---------------+------------------+----------------------+---------+

The speedup increases as the graph becomes larger. At `n = 3000`, the graph has
`1,124,625` edges and `FastHeapDict` reaches a speedup of `2.26x` over the
`heapq` duplicate-entry implementation.


## 11. Experiment 2: changing the density ratio

Experiment 2 fixes `n = 1500` and changes the density ratio. This isolates the
effect of graph density.

+---------+-----------+---------------+------------------+----------------------+---------+--------+
| Density | Edges     | alpha = E/V^2 | FastHeapDict (s) | heapq duplicates (s) | Speedup | Status |
+---------+-----------+---------------+------------------+----------------------+---------+--------+
| 1.0     | 1,124,250 | 0.4997        | 0.525043         | 0.828719             | 1.58x   | WORKS  |
| 0.75    | 843,188   | 0.3748        | 0.378336         | 0.687985             | 1.82x   | WORKS  |
| 0.50    | 562,125   | 0.2498        | 0.254433         | 0.530906             | 2.09x   | WORKS  |
| 0.35    | 393,488   | 0.1749        | 0.179481         | 0.350887             | 1.96x   | WORKS  |
| 0.25    | 281,062   | 0.1249        | 0.128292         | 0.230599             | 1.80x   | WORKS  |
| 0.15    | 168,638   | 0.0750        | 0.075458         | 0.127205             | 1.69x   | WORKS  |
| 0.10    | 112,425   | 0.0500        | 0.049055         | 0.077510             | 1.58x   | WORKS  |
| 0.075   | 84,319    | 0.0375        | 0.035483         | 0.054400             | 1.53x   | WORKS  |
| 0.050   | 56,212    | 0.0250        | 0.023186         | 0.032880             | 1.42x   | WORKS  |
| 0.030   | 33,728    | 0.0150        | 0.014442         | 0.017834             | 1.23x   | WORKS  |
+---------+-----------+---------------+------------------+----------------------+---------+--------+

`FastHeapDict` was faster than the duplicate-entry `heapq` implementation at
every tested density. The smallest tested density ratio where `FastHeapDict`
was still faster was `0.03`. At this point,
`alpha = E / V^2 = 0.0150` and the speedup was `1.23x`.

The speedup is strongest around the middle of the tested density range. The
largest speedup in this experiment was `2.09x` at density ratio `0.50`.


## 12. Experiment 3: priority-queue comparison

Experiment 3 fixes the graph at `n = 1500` and density ratio `0.10`, then
compares the same indexed Dijkstra implementation with different priority
queues.

The methods compared in this experiment were:

- `FastHeapDict`;
- `pqdict`;
- `heapq_duplicates`;
- `heapdict`.

+------------------+-----------------+---------------------------------+---------+---------+----------------------+---------------+
| Method           | Median time (s) | Method time / FastHeapDict time | Updates | Pops    | Stale duplicate pops | Max heap size |
+------------------+-----------------+---------------------------------+---------+---------+----------------------+---------------+
| FastHeapDict     | 0.049316        | 1.00x                           | 112,049 | 899     | 0                    | 898           |
| pqdict           | 0.075793        | 1.54x                           | 112,049 | 899     | 0                    | 898           |
| heapq_duplicates | 0.077155        | 1.56x                           | 112,048 | 111,001 | 110,103              | 111,270       |
| heapdict         | 0.310943        | 6.31x                           | 112,049 | 899     | 0                    | 897           |
+------------------+-----------------+---------------------------------+---------+---------+----------------------+---------------+

`FastHeapDict` was the fastest method in this experiment. It was:

- `1.56x` faster than `heapq_duplicates`;
- `1.54x` faster than `pqdict`;
- `6.31x` faster than `heapdict`.

The heap statistics show the practical reason for the difference. The indexed
methods pop fewer than one thousand heap entries, while the duplicate-entry
method pops more than one hundred thousand entries and processes over one
hundred thousand stale duplicate pops. In this Linux run, `pqdict` was slightly
faster than `heapq_duplicates`, but it was still substantially slower than
`FastHeapDict`.


## 13. Experiment 4: randomized dense stress graphs

Experiment 4 addresses the concern that the original graph construction was
clever but very specific. The goal is to show that `FastHeapDict` is not only
faster on one fixed construction, but also remains effective on several
randomized dense stress graphs.

This experiment fixes `n = 1500` and density ratio `0.25`, then runs the same
randomized graph seeds: `11`, `22`, `33`, `44`, and `55`. The number of active
sinks changes from seed to seed, and the random filler edges also change. Each
seed therefore gives a different graph while preserving the same high-level
dense stress-test purpose.

The updated Experiment 4 compares all four methods:

- `FastHeapDict`;
- `pqdict`;
- `heapq_duplicates`;
- `heapdict`.

The table below reports the median Dijkstra running time for each method on
each randomized graph seed. Lower time is better.

+------+--------------+---------+---------------+------------------+------------+----------------------+--------------+
| Seed | Active sinks | Edges   | alpha = E/V^2 | FastHeapDict (s) | pqdict (s) | heapq duplicates (s) | heapdict (s) |
+------+--------------+---------+---------------+------------------+------------+----------------------+--------------+
| 11   | 310          | 281,062 | 0.1249        | 0.115639         | 0.176482   | 0.230186             | 0.720432     |
| 22   | 271          | 281,062 | 0.1249        | 0.104813         | 0.157949   | 0.202247             | 0.618762     |
| 33   | 251          | 281,062 | 0.1249        | 0.103220         | 0.151738   | 0.186197             | 0.584799     |
| 44   | 372          | 281,062 | 0.1249        | 0.127484         | 0.196769   | 0.291498             | 0.819822     |
| 55   | 293          | 281,062 | 0.1249        | 0.112752         | 0.173773   | 0.217738             | 0.686238     |
+------+--------------+---------+---------------+------------------+------------+----------------------+--------------+

`FastHeapDict` was the fastest method on every randomized graph seed. The
ordering was consistent across all five seeds:

1. `FastHeapDict` was fastest;
2. `pqdict` was second;
3. `heapq_duplicates` was third;
4. `heapdict` was slowest.

The next table summarizes the median running time across the five randomized
graph seeds. Lower median time is better. The relative columns in this table are
computed from the median times in the same table, so the ratios can be verified
directly from the reported values.

+------------------+-----------------+-----------------------------+--------------------------+------------------------------------------------------------+
| Method           | Median time (s) | Speedup vs heapq duplicates | Time / FastHeapDict time | Summary                                                    |
+------------------+-----------------+-----------------------------+--------------------------+------------------------------------------------------------+
| FastHeapDict     | 0.112752        | 1.93x                       | 1.00x                    | fastest method                                             |
| pqdict           | 0.173773        | 1.25x                       | 1.54x                    | faster than heapq_duplicates, but slower than FastHeapDict |
| heapq_duplicates | 0.217738        | 1.00x                       | 1.93x                    | duplicate-entry baseline                                   |
| heapdict         | 0.686238        | 0.32x                       | 6.09x                    | slower than both heapq_duplicates and FastHeapDict         |
+------------------+-----------------+-----------------------------+--------------------------+------------------------------------------------------------+

The benchmark output also reports the median of the per-seed relative ratios.
For `pqdict`, that value is `1.28x` speedup over `heapq_duplicates`, while the
ratio computed directly from the two median times in the table is `1.25x`.
This small difference is expected because the median of ratios is not
necessarily equal to the ratio of medians. Both summaries give the same ordering
and the same interpretation.

The next table summarizes the median heap-operation behavior across the same
five randomized graph seeds.

+------------------+----------------+-------------+-----------------------------+----------------------+
| Method           | Median updates | Median pops | Median stale duplicate pops | Median max heap size |
+------------------+----------------+-------------+-----------------------------+----------------------+
| FastHeapDict     | 221,866        | 1,044       | 0                           | 1,434                |
| pqdict           | 221,866        | 1,044       | 0                           | 1,434                |
| heapq_duplicates | 221,865        | 219,751     | 218,708                     | 221,116              |
| heapdict         | 221,866        | 1,044       | 0                           | 1,434                |
+------------------+----------------+-------------+-----------------------------+----------------------+


This diagnostic table counts high-level priority-queue activity. It explains why the duplicate-entry 
`heapq` implementation is structurally more expensive: it performs many stale duplicate pops and 
reaches a much larger heap size. In contrast, `FastHeapDict`, `pqdict`, and `heapdict` have nearly 
identical high-level indexed-priority-queue behavior. Therefore, the runtime advantage of 
`FastHeapDict` over `pqdict` and `heapdict` does not come from fewer Dijkstra-level updates or pops. 
Instead, it comes from lower constant-factor overhead inside each priority-queue operation. 
`FastHeapDict` uses permanent integer slots and list-based position updates during heap movement, which 
avoids repeated dictionary-based position maintenance inside bubble-up and bubble-down operations.

Combining this diagnostic view with the median running-time results above, `FastHeapDict` was `1.93x` 
faster than `heapq_duplicates` across the five randomized graph seeds. Relative to `FastHeapDict`, `pqdict` 
took about `1.54x` as long, `heapq_duplicates` took about `1.93x` as long, and `heapdict` took about `6.09x` as long.

Together, these results support the main point of Experiment 4. The custom priority queue is not only effective 
on one fixed graph and not only faster than the duplicate-entry `heapq` baseline; it also remains the fastest 
method among the tested priority-queue implementations across several randomized dense stress graphs.



## 14. plots

The CSV results can also be visualized with the provided plotting script:

```
   powershell:

      py ".\benchmarks/python/scripts/plot_benchmark_results.py" --csv ".\benchmarks/python/csv/benchmark_results_python_new.csv" --outdir ".\benchmarks/python/plots"


   On Linux or macOS:

   python3 ./benchmarks/python/scripts/plot_benchmark_results.py --csv ./benchmarks/python/csv/benchmark_results_python_new.csv --outdir ./benchmarks/python/plots

```

The generated plots are:

   - `benchmarks/python/plots/experiment_1_nodes_runtime.png`
   - `benchmarks/python/plots/experiment_2_density_speedup.png`
   - `benchmarks/python/plots/experiment_3_priority_queue_runtime.png`
   - `benchmarks/python/plots/experiment_4_randomized_graphs_speedup.png`
   - `benchmarks/python/plots/experiment_4_randomized_graphs_runtime_by_method.png`
   - `benchmarks/python/plots/experiment_4_randomized_graphs_relative_to_fast.png`

The second plot shows how the benefit of `FastHeapDict` changes as graph
density changes. The break-even line is `1.0x`. Values above this line mean
`FastHeapDict` is faster than the `heapq` duplicate-entry version. The smallest
tested density ratio where `FastHeapDict` was still faster was `0.03`, with a
speedup of `1.23x`.

For Experiment 4, the speedup plot compares all non-heapq methods against the
`heapq_duplicates` baseline across the five randomized graph seeds. Values
above `1.0x` are faster than `heapq_duplicates`, and values below `1.0x` are
slower than `heapq_duplicates`.

The Experiment 4 runtime plot shows the actual median running time of all four
methods for each randomized graph seed. This plot makes the absolute running
cost visible and shows that `FastHeapDict` has the lowest median runtime on
every tested seed.

The Experiment 4 relative-time plot uses `FastHeapDict` as the baseline. It
shows `time / FastHeapDict time` for every method and every graph seed. This is
useful for paper-style presentation because it directly shows how much slower
`pqdict`, `heapq_duplicates`, and `heapdict` are compared with the proposed
method.

These plots are derived directly from `benchmarks/python/csv/benchmark_results_python_new.csv`.


## 15. Spending time

I spent more than 18 hours on the initial implementation and additional time on
the extended experiments, benchmarking, plotting, and report update.      

------------------------------------------------------------------------------------
| ---------> I did not update this section because I spent many many hours, and I  | 
| ---------> do not exactly know how many hours. And I am preparing to implement   |
| ---------> the idea in modern C++ (Based on standard 20) and copmare it to       | 
| ---------> the STL algorithms.                                                   |
------------------------------------------------------------------------------------


## 16. Conclusion

The implementation follows the three-data-structure hint, avoids dictionary
access during heap movement, and preserves the the reference implementation Dijkstra logic while
replacing the priority queue.

The extended Linux experiments show four main results:

   1. When the number of nodes increases at fixed density, `FastHeapDict` becomes
      increasingly faster than the `heapq` duplicate-entry alternative, reaching
      `2.26x` at `n = 3000`.
   2. When the density decreases at fixed `n = 1500`, `FastHeapDict` remains faster
      across all tested density ratios, including the smallest tested density
      ratio of `0.03`, where it still achieves a speedup of `1.23x`.
   3. On the priority-queue comparison graph, `FastHeapDict` is faster than the
      runnable the reference implementation alternatives: `heapq_duplicates`, `pqdict`, and `heapdict`.
   4. On five randomized dense stress graphs, `FastHeapDict` is the fastest
      method among all four tested methods. Based on the median running times, it
      has a speedup of `1.93x` over `heapq_duplicates`; relative to
      `FastHeapDict`, `pqdict` took about `1.54x` as long, `heapq_duplicates` took
      about `1.93x` as long, and `heapdict` took about `6.09x` as long.

Overall, the results support the main goal of the project: a carefully designed
heap+hash priority queue with reduced hashing overhead can make the
decrease-key version of Dijkstra faster than the duplicate-entry version on
large dense graphs. The randomized-graph experiment also shows that
`FastHeapDict` remains the fastest method among the tested alternatives
(`heapq_duplicates`, `pqdict`, and `heapdict`) across multiple randomized dense
graph instances.

