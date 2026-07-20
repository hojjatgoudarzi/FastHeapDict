#pragma once

#include <fastheapdict/fast_heap_dict.hpp>
#include <fastheapdict/graph_generator.hpp>
#include <fastheapdict/timer.hpp>
#include <fastheapdict/types.hpp>

#include <algorithm>
#include <functional>
#include <queue>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace fastheapdict {

inline std::vector<Vertex> reconstruct_path(Vertex target, const std::vector<Vertex>& parent) {
    std::vector<Vertex> path;

    for (Vertex v = target;; v = parent[v]) {
        path.push_back(v);
        if (v == 0U) {
            break;
        }
    }

    std::reverse(path.begin(), path.end());
    return path;
}

/*
 * Matches the Python shortest_indexed timing pattern:
 *
 *   1. Build adjacency list from the edge list.
 *   2. Start the timer.
 *   3. Create and initialize the priority queue.
 *   4. Run Dijkstra.
 *
 * This intentionally does not initialize best[0], matching the
 * Python indexed implementation used in the project.
 */

inline Result dijkstra_fast_heap_dict(Vertex n, const std::vector<EdgeRecord>& edge_list) {
    Graph graph = build_graph(n, edge_list);

    Timer timer;

    FastHeapDict<Vertex, Distance> pq;
    pq.reserve(n);
    pq.insert_or_assign(0U, 0);

    std::vector<Distance> best(n, INF);
    std::vector<Vertex> parent(n, 0U);

    Stats stats;
    stats.max_heap_size = 1U;

    while (!pq.empty()) {
        const auto node = pq.pop();
        const Vertex v = node.key;
        const Distance d = node.priority;

        ++stats.pops;

        if (v == n - 1U) {
            return Result{d, reconstruct_path(v, parent), timer.seconds(), stats};
        }

        for (const auto& edge : graph[v]) {
            const Vertex u = edge.to;
            const Distance new_distance = d + edge.weight;

            if (new_distance < best[u]) {
                ++stats.updates;
                best[u] = new_distance;
                pq.insert_or_assign(u, new_distance);
                parent[u] = v;
                stats.max_heap_size = std::max<std::uint64_t>(stats.max_heap_size, pq.size());
            }
        }
    }

    return Result{INF, {}, timer.seconds(), stats};
}

/*
 * Matches the Python shortest_heapq timing pattern:
 *
 *   1. Build adjacency list from the edge list.
 *   2. Start the timer.
 *   3. Create the duplicate-entry heap.
 *
 * The relaxation step intentionally does not skip already-popped neighbors,
 * matching the Python implementation. Stale entries are handled only when
 * they are popped.
 */

inline Result dijkstra_std_priority_queue_duplicates(Vertex n, const std::vector<EdgeRecord>& edge_list) {
    Graph graph = build_graph(n, edge_list);

    Timer timer;

    using Item = std::pair<Distance, Vertex>;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> pq;

    std::vector<Distance> best(n, INF);
    std::vector<Vertex> parent(n, 0U);
    std::vector<bool> popped(n, false);

    pq.push({0, 0U});
    best[0] = 0;

    Stats stats;
    stats.max_heap_size = 1U;

    while (!pq.empty()) {
        const auto [d, v] = pq.top();
        pq.pop();

        ++stats.pops;

        if (!popped[v]) {
            popped[v] = true;

            if (v == n - 1U) {
                return Result{d, reconstruct_path(v, parent), timer.seconds(), stats};
            }

            for (const auto& edge : graph[v]) {
                const Vertex u = edge.to;
                const Distance new_distance = d + edge.weight;

                if (new_distance < best[u]) {
                    ++stats.updates;
                    best[u] = new_distance;
                    parent[u] = v;
                    pq.push({new_distance, u});
                    stats.max_heap_size = std::max<std::uint64_t>(stats.max_heap_size, pq.size());
                }
            }
        } else {
            ++stats.duplicate_pops;
        }
    }

    return Result{INF, {}, timer.seconds(), stats};
}

/*
 * C++ standard-library decrease-key alternative using std::set.
 * This mirrors the indexed Dijkstra style: one live queue entry per vertex,
 * updated by erase+insert.
 * Like the Python indexed method, best[0] is intentionally not initialized
 * before the first relaxation.
 */

inline Result dijkstra_std_set_decrease_key(Vertex n, const std::vector<EdgeRecord>& edge_list) {
    Graph graph = build_graph(n, edge_list);

    Timer timer;

    using Item = std::pair<Distance, Vertex>;
    std::set<Item> pq;

    std::vector<Distance> best(n, INF);
    std::vector<Vertex> parent(n, 0U);

    pq.insert({0, 0U});

    Stats stats;
    stats.max_heap_size = 1U;

    while (!pq.empty()) {
        const auto it = pq.begin();
        const auto [d, v] = *it;
        pq.erase(it);

        ++stats.pops;

        if (v == n - 1U) {
            return Result{d, reconstruct_path(v, parent), timer.seconds(), stats};
        }

        for (const auto& edge : graph[v]) {
            const Vertex u = edge.to;
            const Distance new_distance = d + edge.weight;

            if (new_distance < best[u]) {
                if (best[u] != INF) {
                    pq.erase({best[u], u});
                }

                ++stats.updates;
                best[u] = new_distance;
                parent[u] = v;
                pq.insert({new_distance, u});
                stats.max_heap_size = std::max<std::uint64_t>(stats.max_heap_size, pq.size());
            }
        }
    }

    return Result{INF, {}, timer.seconds(), stats};
}

/*
 * C++ standard-library duplicate-entry alternative using std::multiset.
 * This is included as a tree-based duplicate-entry baseline.
 */

inline Result dijkstra_std_multiset_duplicates(Vertex n, const std::vector<EdgeRecord>& edge_list) {
    Graph graph = build_graph(n, edge_list);

    Timer timer;

    using Item = std::pair<Distance, Vertex>;
    std::multiset<Item> pq;

    std::vector<Distance> best(n, INF);
    std::vector<Vertex> parent(n, 0U);
    std::vector<bool> popped(n, false);

    pq.insert({0, 0U});
    best[0] = 0;

    Stats stats;
    stats.max_heap_size = 1U;

    while (!pq.empty()) {
        const auto it = pq.begin();
        const auto [d, v] = *it;
        pq.erase(it);

        ++stats.pops;

        if (!popped[v]) {
            popped[v] = true;

            if (v == n - 1U) {
                return Result{d, reconstruct_path(v, parent), timer.seconds(), stats};
            }

            for (const auto& edge : graph[v]) {
                const Vertex u = edge.to;
                const Distance new_distance = d + edge.weight;

                if (new_distance < best[u]) {
                    ++stats.updates;
                    best[u] = new_distance;
                    parent[u] = v;
                    pq.insert({new_distance, u});
                    stats.max_heap_size = std::max<std::uint64_t>(stats.max_heap_size, pq.size());
                }
            }
        } else {
            ++stats.duplicate_pops;
        }
    }

    return Result{INF, {}, timer.seconds(), stats};
}

struct Method {
    std::string name;
    Result (*run)(Vertex, const std::vector<EdgeRecord>&);
};

inline std::vector<Method> two_method_experiment_methods() {
    return {
        {"FastHeapDict", dijkstra_fast_heap_dict},
        {"std_priority_queue_duplicates", dijkstra_std_priority_queue_duplicates},
    };
}

inline std::vector<Method> all_cpp_methods() {
    return {
        {"FastHeapDict", dijkstra_fast_heap_dict},
        {"std_priority_queue_duplicates", dijkstra_std_priority_queue_duplicates},
        {"std_set_decrease_key", dijkstra_std_set_decrease_key},
        {"std_multiset_duplicates", dijkstra_std_multiset_duplicates},
    };
}

} // namespace fastheapdict
