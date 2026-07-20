#pragma once

#include <fastheapdict/timer.hpp>
#include <fastheapdict/types.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>
#include <random>

namespace fastheapdict {

inline std::uint64_t edge_key(Vertex u, Vertex v) noexcept {
    if (u > v) {
        std::swap(u, v);
    }
    return (static_cast<std::uint64_t>(u) << 32U) | static_cast<std::uint64_t>(v);
}

/*
 * Python's round() uses ties-to-even. C++ std::llround uses half-away-from-zero.
 * The Python benchmark uses round(density_ratio * max_edges), so we reproduce
 * the same positive-number behavior here.
 */

inline std::uint64_t python_round_positive(double x) {
    const double floor_value = std::floor(x);
    const double fraction = x - floor_value;
    auto base = static_cast<std::uint64_t>(floor_value);

    constexpr double eps = 1e-12;

    if (fraction < 0.5 - eps) {
        return base;
    }
    if (fraction > 0.5 + eps) {
        return base + 1U;
    }

    return (base % 2U == 0U) ? base : base + 1U;
}

/*
 * Ordered edge container:
 * Python dict preserves insertion order and replacing an existing edge does
 * not move it. This helper keeps the same high-level behavior.
 */

class OrderedEdgeWeights {
public:
    void add(Vertex u, Vertex v, Weight w) {
        if (u == v) {
            return;
        }
        if (u > v) {
            std::swap(u, v);
        }

        const auto key = edge_key(u, v);
        const auto it = index_.find(key);

        if (it == index_.end()) {
            index_[key] = edges_.size();
            edges_.push_back(EdgeRecord{u, v, w});
        } else {
            edges_[it->second].weight = w;
        }
    }

    [[nodiscard]] bool contains(Vertex u, Vertex v) const {
        if (u == v) {
            return true;
        }
        if (u > v) {
            std::swap(u, v);
        }
        return index_.contains(edge_key(u, v));
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return edges_.size();
    }

    [[nodiscard]] const std::vector<EdgeRecord>& edges() const noexcept {
        return edges_;
    }

private:
    std::vector<EdgeRecord> edges_;
    std::unordered_map<std::uint64_t, std::size_t> index_;
};

inline GeneratedGraph construct_density_graph(Vertex n,
                                              double density_ratio,
                                              std::uint32_t seed = 20260619U) {
    if (n < 8U) {
        throw std::invalid_argument("n must be at least 8");
    }
    if (!(density_ratio > 0.0 && density_ratio <= 1.0)) {
        throw std::invalid_argument("density_ratio must be in (0, 1]");
    }

    Timer graph_timer;

    std::mt19937 rng(seed + 1009U * n +
                     static_cast<std::uint32_t>(density_ratio * 1'000'000.0));

    const std::uint64_t max_edges =
        static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(n - 1U) / 2U;

    const std::uint64_t target_edges = std::max<std::uint64_t>(
        1U, std::min<std::uint64_t>(
                max_edges,
                python_round_positive(density_ratio * static_cast<double>(max_edges))));

    const Vertex k = (n - 1U) / 2U;
    const Vertex target = n - 1U;
    const Vertex total_sink_count = n - (k + 1U);

    const std::uint64_t active_raw =
        (target_edges >= k) ? ((target_edges - k) / (static_cast<std::uint64_t>(k) + 1U)) : 0U;

    Vertex active_sinks = static_cast<Vertex>(
        std::max<std::uint64_t>(1U, std::min<std::uint64_t>(total_sink_count, active_raw)));

    std::vector<Vertex> sinks;
    if (active_sinks >= total_sink_count) {
        for (Vertex v = k + 1U; v < n; ++v) {
            sinks.push_back(v);
        }
    } else if (active_sinks == 1U) {
        sinks.push_back(target);
    } else {
        for (Vertex v = k + 1U; v < k + active_sinks; ++v) {
            sinks.push_back(v);
        }
        sinks.push_back(target);
    }

    OrderedEdgeWeights edge_weights;
    edge_weights = OrderedEdgeWeights{};

    std::vector<Weight> base(n, 0);
    for (std::size_t i = 0; i < sinks.size(); ++i) {
        const Vertex v = sinks[i];
        if (v == target) {
            base[v] = static_cast<Weight>(8U * k);
        } else {
            base[v] = static_cast<Weight>(4U * k + static_cast<Vertex>(i));
        }
    }

    for (Vertex u = 1U; u <= k; ++u) {
        edge_weights.add(0U, u, static_cast<Weight>(u));
    }

    for (Vertex v : sinks) {
        edge_weights.add(0U, v, static_cast<Weight>(base[v] + static_cast<Weight>(k) + 1));
        for (Vertex u = 1U; u <= k; ++u) {
            edge_weights.add(u, v, static_cast<Weight>(base[v] + static_cast<Weight>(k) - 2 * static_cast<Weight>(u)));
        }
    }

    if (edge_weights.size() > target_edges) {
        throw std::runtime_error("essential edge count exceeded requested density");
    }

    const Weight huge = static_cast<Weight>(20U * n);
    std::uniform_int_distribution<Vertex> vertex_dist(0U, n - 1U);
    std::uniform_int_distribution<Weight> weight_dist(0, static_cast<Weight>(n - 1U));

    std::uint64_t attempts = 0U;
    const std::uint64_t max_attempts = std::max<std::uint64_t>(1000U, 20U * target_edges);

    while (edge_weights.size() < target_edges && attempts < max_attempts) {
        Vertex u = vertex_dist(rng);
        Vertex v = vertex_dist(rng);
        ++attempts;

        if (u == v) {
            continue;
        }
        if (!edge_weights.contains(u, v)) {
            edge_weights.add(u, v, static_cast<Weight>(huge + weight_dist(rng)));
        }
    }

    if (edge_weights.size() < target_edges) {
        for (Vertex u = 0U; u < n; ++u) {
            for (Vertex v = u + 1U; v < n; ++v) {
                if (edge_weights.size() >= target_edges) {
                    break;
                }
                if (!edge_weights.contains(u, v)) {
                    edge_weights.add(u, v, huge);
                }
            }
            if (edge_weights.size() >= target_edges) {
                break;
            }
        }
    }

    std::vector<EdgeRecord> result = edge_weights.edges();

    GraphInfo info;
    info.n = n;
    info.edges = result.size();
    info.max_edges = max_edges;
    info.requested_density_ratio = density_ratio;
    info.actual_density_ratio = static_cast<double>(result.size()) / static_cast<double>(max_edges);
    info.alpha_e_over_v2 =
        static_cast<double>(result.size()) / (static_cast<double>(n) * static_cast<double>(n));
    info.last_improver = k;
    info.active_sinks = static_cast<Vertex>(sinks.size());
    info.graph_seconds = graph_timer.seconds();

    return GeneratedGraph{std::move(result), info};
}

inline GeneratedGraph construct_randomized_stress_graph(Vertex n,
                                                        double density_ratio,
                                                        std::uint32_t graph_seed,
                                                        std::uint32_t seed = 20260619U) {
    if (n < 8U) {
        throw std::invalid_argument("n must be at least 8");
    }
    if (!(density_ratio > 0.0 && density_ratio <= 1.0)) {
        throw std::invalid_argument("density_ratio must be in (0, 1]");
    }

    Timer graph_timer;

    std::mt19937 rng(seed + 7919U * graph_seed + 1009U * n +
                     static_cast<std::uint32_t>(density_ratio * 1'000'000.0));

    const std::uint64_t max_edges =
        static_cast<std::uint64_t>(n) * static_cast<std::uint64_t>(n - 1U) / 2U;

    const std::uint64_t target_edges = std::max<std::uint64_t>(
        1U, std::min<std::uint64_t>(
                max_edges,
                python_round_positive(density_ratio * static_cast<double>(max_edges))));

    const Vertex k = (n - 1U) / 2U;
    const Vertex target = n - 1U;
    const Vertex total_sink_count = n - (k + 1U);

    const std::uint64_t raw_max_active =
        (target_edges >= k) ? ((target_edges - k) / (static_cast<std::uint64_t>(k) + 1U)) : 0U;

    Vertex max_active_sinks = static_cast<Vertex>(
        std::max<std::uint64_t>(1U, std::min<std::uint64_t>(total_sink_count, raw_max_active)));

    Vertex min_active_sinks =
        std::max<Vertex>(1U, static_cast<Vertex>(0.65 * static_cast<double>(max_active_sinks)));

    std::uniform_int_distribution<Vertex> active_dist(min_active_sinks, max_active_sinks);
    Vertex active_sinks = active_dist(rng);

    std::vector<Vertex> sinks;
    std::vector<Vertex> non_target_candidates;
    for (Vertex v = k + 1U; v < target; ++v) {
        non_target_candidates.push_back(v);
    }

    if (active_sinks >= total_sink_count) {
        for (Vertex v = k + 1U; v < n; ++v) {
            sinks.push_back(v);
        }
    } else if (active_sinks == 1U) {
        sinks.push_back(target);
    } else {
        std::shuffle(non_target_candidates.begin(), non_target_candidates.end(), rng);
        for (Vertex i = 0U; i < active_sinks - 1U; ++i) {
            sinks.push_back(non_target_candidates[i]);
        }
        sinks.push_back(target);
        std::shuffle(sinks.begin(), sinks.end(), rng);
    }

    OrderedEdgeWeights edge_weights;

    std::vector<Weight> base(n, 0);
    std::vector<Vertex> non_target_sinks;
    for (Vertex v : sinks) {
        if (v != target) {
            non_target_sinks.push_back(v);
        }
    }

    std::vector<Weight> possible_bases;
    const Vertex upper =
        static_cast<Vertex>(6U * k + std::max<std::size_t>(2U, non_target_sinks.size() + 2U));

    for (Vertex x = 3U * k; x < upper; ++x) {
        possible_bases.push_back(static_cast<Weight>(x));
    }

    std::shuffle(possible_bases.begin(), possible_bases.end(), rng);

    for (std::size_t i = 0; i < non_target_sinks.size(); ++i) {
        base[non_target_sinks[i]] = possible_bases[i];
    }

    base[target] = static_cast<Weight>(8U * k);

    for (Vertex u = 1U; u <= k; ++u) {
        edge_weights.add(0U, u, static_cast<Weight>(u));
    }

    const Vertex direct_extra_max = std::max<Vertex>(2U, k / 8U + 1U);
    std::uniform_int_distribution<Vertex> direct_extra_dist(1U, direct_extra_max);

    for (Vertex v : sinks) {
        const Vertex direct_extra = direct_extra_dist(rng);
        edge_weights.add(0U, v, static_cast<Weight>(base[v] + static_cast<Weight>(k) + static_cast<Weight>(direct_extra)));

        for (Vertex u = 1U; u <= k; ++u) {
            edge_weights.add(u, v, static_cast<Weight>(base[v] + static_cast<Weight>(k) - 2 * static_cast<Weight>(u)));
        }
    }

    if (edge_weights.size() > target_edges) {
        throw std::runtime_error("essential edge count exceeded requested density");
    }

    const Weight huge = static_cast<Weight>(20U * n);
    std::uniform_int_distribution<Vertex> vertex_dist(0U, n - 1U);
    std::uniform_int_distribution<Weight> weight_dist(0, static_cast<Weight>(n - 1U));

    std::uint64_t attempts = 0U;
    const std::uint64_t max_attempts = std::max<std::uint64_t>(1000U, 20U * target_edges);

    while (edge_weights.size() < target_edges && attempts < max_attempts) {
        Vertex u = vertex_dist(rng);
        Vertex v = vertex_dist(rng);
        ++attempts;

        if (u == v) {
            continue;
        }
        if (!edge_weights.contains(u, v)) {
            edge_weights.add(u, v, static_cast<Weight>(huge + weight_dist(rng)));
        }
    }

    if (edge_weights.size() < target_edges) {
        for (Vertex u = 0U; u < n; ++u) {
            for (Vertex v = u + 1U; v < n; ++v) {
                if (edge_weights.size() >= target_edges) {
                    break;
                }
                if (!edge_weights.contains(u, v)) {
                    edge_weights.add(u, v, static_cast<Weight>(huge + weight_dist(rng)));
                }
            }
            if (edge_weights.size() >= target_edges) {
                break;
            }
        }
    }

    std::vector<EdgeRecord> result = edge_weights.edges();

    GraphInfo info;
    info.n = n;
    info.edges = result.size();
    info.max_edges = max_edges;
    info.requested_density_ratio = density_ratio;
    info.actual_density_ratio = static_cast<double>(result.size()) / static_cast<double>(max_edges);
    info.alpha_e_over_v2 =
        static_cast<double>(result.size()) / (static_cast<double>(n) * static_cast<double>(n));
    info.last_improver = k;
    info.active_sinks = static_cast<Vertex>(sinks.size());
    info.graph_seconds = graph_timer.seconds();

    return GeneratedGraph{std::move(result), info};
}

inline Distance expected_distance(const GraphInfo& info) noexcept {
    return static_cast<Distance>(8U * info.last_improver);
}

inline std::vector<Vertex> expected_path(const GraphInfo& info) {
    return {0U, info.last_improver, info.n - 1U};
}

inline Graph build_graph(Vertex n, const std::vector<EdgeRecord>& edge_list) {
    Graph graph(n);

    for (const auto& edge : edge_list) {
        graph[edge.u].push_back(Edge{edge.v, edge.weight});
        graph[edge.v].push_back(Edge{edge.u, edge.weight});
    }

    return graph;
}

} // namespace fastheapdict
