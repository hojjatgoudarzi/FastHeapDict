# FastHeapDict Research Project
## FastHeapDict in C++20

**Author:** `Hojjat Torabi Goudarzi`

## 1. Project goal

The Python part of this project introduced `FastHeapDict`, a heap+hash priority
queue designed for Dijkstra's algorithm with efficient decrease-key behavior.
The main purpose of the C++20 part is to implement the same idea in modern C++,
run the same style of benchmark experiments, and compare it with standard C++
priority-queue alternatives.

The C++ implementation keeps the same permanent-slot idea from the Python
implementation, but uses C++ containers and value types:

   1. a hash table from each key to a permanent slot number;
   2. a position vector from each slot to the key's current heap index;
   3. a binary min-heap storing entries containing the priority, key, and slot.

The benchmark then evaluates the C++ `FastHeapDict` implementation against:

   - `std::priority_queue` with duplicate entries;
   - `std::set` used as a decrease-key-style priority queue;
   - `std::multiset` used as a duplicate-entry ordered-container alternative.

The goal is not only to show that the idea works in Python, but also to check
whether the same design remains useful when implemented in a compiled language
and compared against C++ standard-library data structures.

## 2. Repository files

- `cpp20/include/fastheapdict/` — public header-only library and benchmark support headers.
- `cpp20/src/main.cpp` — benchmark command-line executable.
- `cpp20/tests/` — CTest correctness target.
- `cpp20/examples/` — basic library usage.
- `benchmarks/cpp20/csv/` — canonical CSV data and captured text output.
- `benchmarks/cpp20/scripts/` — plotting script.
- `benchmarks/cpp20/plots/` — generated plots and summary tables.

## 3. Running the C++20 experiment

The authoritative and tested build, test, benchmark, and plotting commands are maintained in `docs/RUNNING_BENCHMARKS.md`. The project is configured from the repository root with `cmake -S cpp20 -B cpp20/build`, and the benchmark executable is generated at `cpp20/build/FastHeapDict`.

The reference benchmark run used:

- OS: `Fedora 44`
- Compiler: `GCC 16.1.1 (Red Hat 16.1.1-2)`
- CMake: `4.3.0`
- Language standard: `C++20`
- Build type: `Release`
- Optimization flags: `-O3 -march=native -DNDEBUG`
- Experiments 1 and 2 trials: `3`
- Experiment 3 trials: `5`
- Experiment 3 density ratio: `0.10`
- Experiment 4 graph seeds: `11, 22, 33, 44, 55`
- Experiment 4 trials per seed: `3`
- Experiment 4 graph size: `n = 1500`
- Experiment 4 density ratio: `0.25`

The declared build requirement is CMake `3.22` or newer and a C++20-capable compiler.

## 4. Relationship to the Python implementation

The C++20 implementation is the same data-structure idea as the Python
`FastHeapDict` implementation. The name is intentionally kept the same in both
languages because the paper-level contribution is the priority-queue design, not
a language-specific class name.

The main structural mapping is:

+------------------+----------------------------------------+------------------------------------------+
| Python structure | C++20 structure                        | Purpose                                  |
+------------------+----------------------------------------+------------------------------------------+
| `_slot`          | `std::unordered_map<Key, std::size_t>` | maps each key to a permanent slot        |
| `_pos`           | `std::vector<int>`                     | maps each slot to the current heap index |
| `_heap`          | `std::vector<Node>`                    | stores binary-heap entries               |
+------------------+----------------------------------------+------------------------------------------+

Each C++ heap node stores the same logical information as the Python heap entry:

```cpp
   struct Node {
      Priority priority;
      Key key;
      std::size_t slot;
   };
```

Therefore, the C++ implementation still follows the same three-part design:
permanent slots, a position vector, and a binary min-heap whose entries carry
their slot. Heap movement updates positions by integer slot rather than by
repeated hash-table lookups.

The C++ Dijkstra implementations also preserve the timing rule used in the
Python report: adjacency-list construction is performed first, and the timer
starts immediately after the adjacency list has been built. This keeps the timed
region focused on priority-queue processing and Dijkstra relaxation rather than
graph construction.

## 5. Priority queues compared in C++20

The C++ benchmark compares four methods.

   - `FastHeapDict`: the custom permanent-slot indexed binary heap.
   - `std_priority_queue_duplicates`: a standard `std::priority_queue` solution
     that pushes a new entry after each successful improvement and skips stale
     entries when popped.
   - `std_set_decrease_key`: a `std::set`-based decrease-key alternative that
     erases the old `(distance, vertex)` pair before inserting the improved one.
   - `std_multiset_duplicates`: a `std::multiset` duplicate-entry alternative.

This set of baselines is useful because it separates two questions. First, it
checks whether `FastHeapDict` is faster than the standard duplicate-entry heap
approach. Second, it compares `FastHeapDict` with tree-based standard-library
alternatives that can avoid duplicate heap entries but pay higher ordered-tree
maintenance costs.

## 6. Time and space complexity

The asymptotic complexity of the C++ `FastHeapDict` version is the same as the
Python version.

With `FastHeapDict`, the priority queue contains at most one live entry per
vertex. Insertions, priority updates, and minimum removals take `O(log V)` time,
while the hash-table lookup used to locate a key takes expected `O(1)` time.
Therefore, the Dijkstra implementation runs in:

`O((V + E) log V)`

The priority queue stores one slot, one position entry, and at most one live heap
entry per vertex, so the priority-queue auxiliary space is `O(V)`. Including the
adjacency list, the total space complexity is `O(V + E)`.

The duplicate-entry approaches can insert a new priority-queue entry for every
successful improvement. In dense stress graphs, this can make the priority queue
grow close to the number of successful relaxations, which is much larger than
the number of vertices. This does not change the correctness of Dijkstra, but it
creates many stale entries and a much larger queue to process.

The `std::set` version avoids duplicate entries, but every operation is a
balanced-tree operation with different constant factors and memory behavior from
the vector-backed binary heap used by `FastHeapDict`.

## 7. Constructed benchmark graphs

The C++ benchmark uses the same high-level graph construction strategy as the
Python experiments.

Experiments 1, 2, and 3 use deterministic adjustable-density graphs. The graph
is undirected, positively weighted, and controlled by a density ratio measured
relative to the complete undirected graph:

`density ratio = E / (V * (V - 1) / 2)`

The report also records:

`alpha = E / V^2`

The construction keeps the improver/sink stress-test idea. Vertex `0` is the
source. A block of vertices acts as improvers, and a block of active sinks
receives repeated tentative-distance improvements. The target vertex is chosen
so that the duplicate-entry implementation has to process many stale entries
before termination. Large-weight filler edges are added to reach the requested
density without changing the intended shortest path.

Experiment 4 uses randomized dense stress graphs. The graph size and density
are fixed, but the active sink set, active sink count, base distances, and
filler edges vary by graph seed. This tests whether the result is robust across
several graph instances rather than depending on only one fixed construction.

## 8. Correctness and reproducibility checks

Before the benchmark starts, the program runs self-tests. These tests compare
the priority-queue behavior against reference behavior and compare Dijkstra
results across multiple randomly generated positive-weight graphs.

The benchmark then checks the expected shortest path on the constructed graphs.
All methods must return the same expected answer before their timing result is
accepted.

The submitted C++20 output reported:

- `Self-tests: PASS (FastHeapDict + 100 PQ sequences + 500 graphs)`

The benchmark command fixes the graph sizes, density ratios, graph seeds, and
trial counts. This makes the experiment reproducible from the command line.

## 9. Benchmark method

Each experiment uses the same edge list for all compared methods and all trials
within that experiment. The adjacency list is built before the timed region. The
timer starts immediately after adjacency construction and before the priority
queue and Dijkstra loop begin.

To reduce measurement bias:

   - method order is rotated between trials;
   - every method is checked against the expected shortest-path result;
   - each reported runtime is a median over repeated trials;
   - CSV and text output are both produced from the same benchmark run.

For two-method experiments, speedup is computed as:

`std::priority_queue duplicate-entry median time / FastHeapDict median time`

For multi-method experiments, `speedup vs duplicate` uses
`std_priority_queue_duplicates` as the baseline:

`std_priority_queue duplicate-entry median time / method median time`

A value greater than `1.00x` means the method is faster than
`std_priority_queue_duplicates`. The `time / FastHeapDict time` value uses
`FastHeapDict` as the baseline; values greater than `1.00x` mean that the method
is slower than `FastHeapDict`.

## 10. Experiment 1: changing the number of nodes

Experiment 1 keeps the density ratio fixed at `0.25` and changes the number of
vertices. This isolates the effect of increasing graph size.

+-------+-----------+---------+---------------+------------------+------------------------------------+---------+
| n     | Edges     | Density | alpha = E/V^2 | FastHeapDict (s) | std::priority_queue duplicates (s) | Speedup |
+-------+-----------+---------+---------------+------------------+------------------------------------+---------+
| 500   | 31,188    | 0.2500  | 0.1248        | 0.000778         | 0.008943                           | 11.50x  |
| 1,000 | 124,875   | 0.2500  | 0.1249        | 0.003122         | 0.041968                           | 13.44x  |
| 1,500 | 281,062   | 0.2500  | 0.1249        | 0.008582         | 0.103429                           | 12.05x  |
| 2,000 | 499,750   | 0.2500  | 0.1249        | 0.010428         | 0.106022                           | 10.17x  |
| 2,500 | 780,938   | 0.2500  | 0.1250        | 0.015138         | 0.176501                           | 11.66x  |
| 3,000 | 1,124,625 | 0.2500  | 0.1250        | 0.015592         | 0.270049                           | 17.32x  |
+-------+-----------+---------+---------------+------------------+------------------------------------+---------+

`FastHeapDict` was faster than the duplicate-entry `std::priority_queue`
baseline for every graph size in this experiment. At `n = 500`, the speedup was
`11.50x`. At `n = 3000`, where the graph has `1,124,625` edges,
the speedup reached `17.32x`.

The main trend is clear: as the graph grows, the duplicate-entry queue pays a
large cost for stale entries and larger heap sizes, while `FastHeapDict` keeps
only one live entry per vertex. The absolute C++ times are much smaller than the
Python times, but the structural difference between the two priority-queue
strategies becomes even more visible.

## 11. Experiment 2: changing the density ratio

Experiment 2 fixes `n = 1500` and changes the density ratio. This isolates the
effect of graph density.

+---------+-----------+---------------+------------------+------------------------------------+---------+--------+
| Density | Edges     | alpha = E/V^2 | FastHeapDict (s) | std::priority_queue duplicates (s) | Speedup | Status |
+---------+-----------+---------------+------------------+------------------------------------+---------+--------+
| 1       | 1,124,250 | 0.4997        | 0.008486         | 0.121276                           | 14.29x  | WORKS  |
| 0.75    | 843,188   | 0.3748        | 0.008039         | 0.125288                           | 15.59x  | WORKS  |
| 0.5     | 562,125   | 0.2498        | 0.006937         | 0.121001                           | 17.44x  | WORKS  |
| 0.35    | 393,488   | 0.1749        | 0.005080         | 0.079402                           | 15.63x  | WORKS  |
| 0.25    | 281,062   | 0.1249        | 0.004099         | 0.054588                           | 13.32x  | WORKS  |
| 0.15    | 168,638   | 0.0750        | 0.002380         | 0.031310                           | 13.16x  | WORKS  |
| 0.1     | 112,425   | 0.0500        | 0.001884         | 0.022632                           | 12.01x  | WORKS  |
| 0.075   | 84,319    | 0.0375        | 0.001447         | 0.015353                           | 10.61x  | WORKS  |
| 0.05    | 56,212    | 0.0250        | 0.000920         | 0.009725                           | 10.57x  | WORKS  |
| 0.03    | 33,728    | 0.0150        | 0.000585         | 0.005647                           | 9.65x   | WORKS  |
+---------+-----------+---------------+------------------+------------------------------------+---------+--------+

`FastHeapDict` was faster than the duplicate-entry `std::priority_queue`
baseline at every tested density. The smallest tested density ratio was `0.03`,
where `FastHeapDict` was still `9.65x` faster. The largest
speedup in this experiment occurred at density ratio `0.50`, where the speedup
was `17.44x`.

The result is important because it shows that the advantage is not limited to
complete or nearly complete graphs. Even when the density ratio is reduced to
`0.03`, the permanent-slot priority queue remains substantially faster in this
constructed workload.

## 12. Experiment 3: C++ priority-queue comparison

Experiment 3 fixes the graph at `n = 1500` and density ratio `0.10`, then
compares `FastHeapDict` with three standard-library priority-queue approaches.

The methods compared in this experiment were:

   - `FastHeapDict`;
   - `std_priority_queue_duplicates`;
   - `std_set_decrease_key`;
   - `std_multiset_duplicates`.

+-------------------------------+-----------------+--------------------------+-------------------------------------------+---------+---------+----------------------+---------------+
| Method                        | Median time (s) | Time / FastHeapDict time | Speedup vs std::priority_queue duplicates | Updates | Pops    | Stale duplicate pops | Max heap size |
+-------------------------------+-----------------+--------------------------+-------------------------------------------+---------+---------+----------------------+---------------+
| FastHeapDict                  | 0.001842        | 1.00x                    | 10.51x                                    | 112,033 | 899     | 0                    | 897           |
| std_priority_queue_duplicates | 0.019360        | 10.51x                   | 1.00x                                     | 112,032 | 111,001 | 110,103              | 111,243       |
| std_set_decrease_key          | 0.010513        | 5.71x                    | 1.84x                                     | 112,033 | 899     | 0                    | 897           |
| std_multiset_duplicates       | 0.021280        | 11.55x                   | 0.91x                                     | 112,032 | 111,001 | 110,103              | 111,243       |
+-------------------------------+-----------------+--------------------------+-------------------------------------------+---------+---------+----------------------+---------------+

`FastHeapDict` was the fastest method in this experiment. It was
`10.51x` faster than the duplicate-entry
`std::priority_queue` baseline. It was also `5.71x` faster than the
`std::set` decrease-key alternative and `11.55x` faster than the
`std::multiset` duplicate-entry alternative.

The heap-operation statistics explain the difference between the indexed and
duplicate-entry approaches. `FastHeapDict` and `std::set` both pop only `899`
entries and have no stale duplicate pops. The duplicate-entry methods pop more
than `111,000` entries and process more than `110,000` stale duplicates. The
`std::set` method avoids these duplicates, but it is still slower than
`FastHeapDict`, which suggests that the vector-backed heap with integer slot
updates has much lower constant-factor overhead than the tree-based approach.

## 13. Experiment 4: randomized dense stress graphs

Experiment 4 tests whether the result is robust across several randomized dense
stress graphs. The experiment fixes `n = 1500` and density ratio `0.25`, then
uses graph seeds `11`, `22`, `33`, `44`, and `55`.

The table below reports the median Dijkstra running time for each method on each
randomized graph seed. Lower time is better.

+------+--------------+---------+---------------+------------------+------------------------------------+---------------------------+------------------------------+
| Seed | Active sinks | Edges   | alpha = E/V^2 | FastHeapDict (s) | std::priority_queue duplicates (s) | std::set decrease-key (s) | std::multiset duplicates (s) |
+------+--------------+---------+---------------+------------------+------------------------------------+---------------------------+------------------------------+
| 11   | 308          | 281,062 | 0.1249        | 0.003304         | 0.055201                           | 0.057951                  | 0.113341                     |
| 22   | 270          | 281,062 | 0.1249        | 0.002832         | 0.049830                           | 0.045843                  | 0.095882                     |
| 33   | 303          | 281,062 | 0.1249        | 0.003855         | 0.050241                           | 0.051738                  | 0.117295                     |
| 44   | 265          | 281,062 | 0.1249        | 0.003021         | 0.042370                           | 0.043169                  | 0.097723                     |
| 55   | 311          | 281,062 | 0.1249        | 0.003348         | 0.056428                           | 0.058424                  | 0.110485                     |
+------+--------------+---------+---------------+------------------+------------------------------------+---------------------------+------------------------------+

`FastHeapDict` was the fastest method on every randomized graph seed. The
duplicate-entry `std::priority_queue` baseline was consistently much slower than
`FastHeapDict`, and the `std::multiset` duplicate-entry method was the slowest
method on all five seeds.

The next table summarizes the median running time across the five randomized
graph seeds.

+-------------------------------+-----------------+-------------------------------------------+--------------------------+-------------------------------------+
| Method                        | Median time (s) | Speedup vs std::priority_queue duplicates | Time / FastHeapDict time | Summary                             |
+-------------------------------+-----------------+-------------------------------------------+--------------------------+-------------------------------------+
| FastHeapDict                  | 0.003304        | 15.20x                                    | 1.00x                    | fastest method                      |
| std_priority_queue_duplicates | 0.050241        | 1.00x                                     | 15.20x                   | duplicate-entry baseline            |
| std_set_decrease_key          | 0.051738        | 0.97x                                     | 15.66x                   | tree-based decrease-key alternative |
| std_multiset_duplicates       | 0.110485        | 0.45x                                     | 33.44x                   | duplicate-entry tree baseline       |
+-------------------------------+-----------------+-------------------------------------------+--------------------------+-------------------------------------+

Using the median running times across the five graph seeds, `FastHeapDict` was
`15.20x` faster than the duplicate-entry
`std::priority_queue` baseline. The `std::set` decrease-key alternative was
close to the duplicate-entry heap baseline in this experiment, but it was still
about `15.66x` slower than `FastHeapDict`. The
`std::multiset` duplicate-entry alternative was about `33.44x` slower than
`FastHeapDict`.

The next table summarizes the median high-level priority-queue behavior across
the five randomized graph seeds.

+-------------------------------+----------------+-------------+-----------------------------+----------------------+
| Method                        | Median updates | Median pops | Median stale duplicate pops | Median max heap size |
+-------------------------------+----------------+-------------+-----------------------------+----------------------+
| FastHeapDict                  | 229,248        | 1,054       | 0                           | 1,435                |
| std_priority_queue_duplicates | 229,247        | 227,251     | 226,198                     | 228,498              |
| std_set_decrease_key          | 229,248        | 1,054       | 0                           | 1,435                |
| std_multiset_duplicates       | 229,247        | 227,251     | 226,198                     | 228,498              |
+-------------------------------+----------------+-------------+-----------------------------+----------------------+

This diagnostic view shows the same structural pattern seen in Experiment 3.
`FastHeapDict` and `std::set` avoid stale duplicate pops and keep the maximum
queue size close to the number of vertices. The duplicate-entry methods perform
about `229,000` pops and process about `228,000` stale duplicate entries at the
median seed. This is the practical cost of the duplicate-entry approach.

The comparison with `std::set` is also useful. Both `FastHeapDict` and
`std::set` avoid duplicates at the Dijkstra level, but `FastHeapDict` is much
faster. That difference is not caused by fewer successful relaxations or fewer
Dijkstra-level pops. It comes from the priority queue itself: `FastHeapDict`
updates heap positions by integer slot inside a contiguous vector-backed heap,
while `std::set` pays balanced-tree overhead for erase and insert operations.

## 14. Plots

The C++20 CSV results can be visualized with:

```bash
   python3 ./plot_benchmark_results_cpp20.py \
      --csv benchmarks/cpp20/csv/benchmark_results_cpp20_new.csv \
      --outdir ./plots_cpp20
```

The generated plots for the reference C++20 run are:

   - `plots_cpp20/experiment_1_nodes_runtime_cpp20.png`
   - `plots_cpp20/experiment_2_density_speedup_cpp20.png`
   - `plots_cpp20/experiment_3_priority_queue_runtime_cpp20.png`
   - `plots_cpp20/experiment_4_randomized_graphs_speedup_cpp20.png`
   - `plots_cpp20/experiment_4_randomized_graphs_runtime_by_method_cpp20.png`
   - `plots_cpp20/experiment_4_randomized_graphs_relative_to_fast_cpp20.png`

The first plot shows the runtime growth as the number of vertices increases at
fixed density. The second plot shows the speedup over the duplicate-entry
`std::priority_queue` baseline as density changes. The break-even line is
`1.0x`; all tested density points are well above this line.

The Experiment 3 plot compares all four C++ priority-queue implementations on
the same graph. The three Experiment 4 plots show the randomized-graph results
from three perspectives: speedup over the duplicate-entry baseline, absolute
runtime by method, and runtime relative to `FastHeapDict`.

These plots are derived directly from `benchmark_results_cpp20.csv`.

## 15. Spending time

This C++20 extension required additional implementation, debugging, and
benchmarking work beyond the Python project. The work included translating the
three-part `FastHeapDict` design to C++20, implementing the standard-library
baselines, matching the Python timing rule, adding command-line options,
producing CSV and TXT output, fixing the project naming, and preparing the
plotting script and plots for the final benchmark run.

## 16. Conclusion

The C++20 implementation confirms the main idea of the Python project in a
compiled-language setting. The same permanent-slot priority queue design works
cleanly in C++ and remains faster than the tested standard-library alternatives
on the constructed Dijkstra workloads.

The C++20 experiments show four main results:

   1. When the number of vertices increases at fixed density, `FastHeapDict`
      remains faster than the duplicate-entry `std::priority_queue` baseline and
      reaches `17.32x` speedup at `n = 3000`.
   2. When graph density changes at fixed `n = 1500`, `FastHeapDict` is faster at
      every tested density ratio, including the smallest tested density ratio
      `0.03`, where it still achieves `9.65x` speedup.
   3. In the C++ priority-queue comparison, `FastHeapDict` is faster than
      `std::priority_queue` duplicates, `std::set` decrease-key, and
      `std::multiset` duplicates.
   4. Across five randomized dense stress graphs, `FastHeapDict` is the fastest
      method on every graph seed. Based on median running times across the
      seeds, it is `15.20x` faster than the duplicate-entry
      `std::priority_queue` baseline.

Overall, the C++ results strongly support the project hypothesis. A carefully
implemented heap+hash priority queue with permanent slot indexing can avoid the
large duplicate-entry overhead of ordinary heaps while also avoiding the higher
constant factors of tree-based decrease-key alternatives. The result is a
simple, reproducible, and practical priority queue for decrease-key-heavy
Dijkstra workloads.
