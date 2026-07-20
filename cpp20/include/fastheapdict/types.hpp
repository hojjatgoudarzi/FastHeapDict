#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace fastheapdict {

using Vertex = std::uint32_t;
using Weight = std::int32_t;
using Distance = std::int64_t;

inline constexpr Distance INF = std::numeric_limits<Distance>::max() / 4;

struct Edge {
    Vertex to{};
    Weight weight{};
};

struct EdgeRecord {
    Vertex u{};
    Vertex v{};
    Weight weight{};
};

using Graph = std::vector<std::vector<Edge>>;

struct Stats {
    std::uint64_t updates{};
    std::uint64_t pops{};
    std::uint64_t duplicate_pops{};
    std::uint64_t max_heap_size{};
};

struct Result {
    Distance distance{INF};
    std::vector<Vertex> path{};
    double seconds{};
    Stats stats{};
};

struct GraphInfo {
    Vertex n{};
    std::uint64_t edges{};
    std::uint64_t max_edges{};
    double requested_density_ratio{};
    double actual_density_ratio{};
    double alpha_e_over_v2{};
    Vertex last_improver{};
    Vertex active_sinks{};
    double graph_seconds{};
};

struct GeneratedGraph {
    std::vector<EdgeRecord> edges;
    GraphInfo info;
};

} // namespace fastheapdict
