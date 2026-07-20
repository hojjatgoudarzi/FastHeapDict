#pragma once

#include <fastheapdict/dijkstra.hpp>
#include <fastheapdict/fast_heap_dict.hpp>
#include <fastheapdict/types.hpp>

#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace fastheapdict {

inline void require_condition(bool condition, const std::string& message) {
    if (!condition) {
        throw std::runtime_error("self-test failed: " + message);
    }
}

inline void verify_fast_heap_dict_basic() {
    FastHeapDict<int, int> pq;
    pq.insert_or_assign(1, 30);
    pq.insert_or_assign(2, 20);
    pq.insert_or_assign(3, 10);
    pq.insert_or_assign(1, 5);

    const auto a = pq.pop();
    const auto b = pq.pop();
    const auto c = pq.pop();

    require_condition(a.key == 1 && a.priority == 5, "first pop");
    require_condition(b.key == 3 && b.priority == 10, "second pop");
    require_condition(c.key == 2 && c.priority == 20, "third pop");
    require_condition(pq.empty(), "heap should be empty");
}

inline void verify_randomized_priority_queue(std::uint32_t seed = 20260617U) {
    std::mt19937 rng(seed);
    int next_priority = 0;

    for (int sequence = 0; sequence < 100; ++sequence) {
        FastHeapDict<int, int> pq;
        std::unordered_map<int, int> reference;

        for (int op = 0; op < 200; ++op) {
            const bool do_pop = !reference.empty() && (rng() % 100U) < 35U;

            if (do_pop) {
                const auto node = pq.pop();

                const auto expected_it = std::min_element(
                    reference.begin(),
                    reference.end(),
                    [](const auto& a, const auto& b) {
                        return a.second < b.second;
                    });

                require_condition(expected_it != reference.end(), "reference should not be empty");
                require_condition(node.priority == expected_it->second, "priority mismatch during randomized PQ pop");
                require_condition(reference[node.key] == node.priority, "key-priority mismatch during randomized PQ pop");
                reference.erase(node.key);
            } else {
                const int key = static_cast<int>(rng() % 50U);
                ++next_priority;
                const int priority =
                    (static_cast<int>(rng() % 2'000'001U) - 1'000'000) * 1'000 + next_priority;

                pq.insert_or_assign(key, priority);
                reference[key] = priority;
            }

            require_condition(pq.size() == reference.size(), "PQ size mismatch");
        }

        while (!reference.empty()) {
            const auto node = pq.pop();

            const auto expected_it = std::min_element(
                reference.begin(),
                reference.end(),
                [](const auto& a, const auto& b) {
                    return a.second < b.second;
                });

            require_condition(expected_it != reference.end(), "reference should not be empty at drain");
            require_condition(node.priority == expected_it->second, "priority mismatch while draining PQ");
            require_condition(reference[node.key] == node.priority, "key-priority mismatch while draining PQ");
            reference.erase(node.key);
        }

        require_condition(pq.empty(), "PQ should be empty after drain");
    }
}

inline void verify_randomized_dijkstra(std::uint32_t seed = 20260617U) {
    std::mt19937 rng(seed);

    for (int graph_id = 0; graph_id < 500; ++graph_id) {
        const Vertex n = 2U + static_cast<Vertex>(rng() % 17U);
        OrderedEdgeWeights weights;

        for (Vertex u = 0U; u + 1U < n; ++u) {
            weights.add(u, u + 1U, static_cast<Weight>(1U + (rng() % 100U)));
        }

        for (Vertex u = 0U; u < n; ++u) {
            for (Vertex v = u + 1U; v < n; ++v) {
                if (!weights.contains(u, v) && (rng() % 100U) < 30U) {
                    weights.add(u, v, static_cast<Weight>(1U + (rng() % 100U)));
                }
            }
        }

        const std::vector<EdgeRecord> edges = weights.edges();

        const Result fast = dijkstra_fast_heap_dict(n, edges);
        const Result dup = dijkstra_std_priority_queue_duplicates(n, edges);
        const Result set_result = dijkstra_std_set_decrease_key(n, edges);
        const Result multiset_result = dijkstra_std_multiset_duplicates(n, edges);

        require_condition(fast.distance == dup.distance, "FastHeapDict vs priority_queue distance mismatch");
        require_condition(fast.distance == set_result.distance, "FastHeapDict vs std::set distance mismatch");
        require_condition(fast.distance == multiset_result.distance, "FastHeapDict vs multiset distance mismatch");
    }
}

inline void run_self_tests() {
    verify_fast_heap_dict_basic();
    verify_randomized_priority_queue();
    verify_randomized_dijkstra();

    std::cout << "Self-tests: PASS (FastHeapDict + 100 PQ sequences + 500 graphs)\n";
}

} // namespace fastheapdict
