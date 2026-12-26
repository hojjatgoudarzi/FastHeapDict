// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/fastheapdict.hpp>
#include <fastheapdict/algorithms/static_graph.hpp>
#include <fastheapdict/algorithms/incremental_graph.hpp>
#include <fastheapdict/graph/csr_graph.hpp>
#include <memory>
#include <type_traits>

namespace fastheapdict::search {
using graph::Vertex;
using graph::Cost;
using graph::DynamicGraph;
using algorithms::GraphPriority;
using algorithms::DynamicPriority;
using algorithms::PathResult;
using algorithms::ShortestPaths;
using algorithms::SpanningForest;

enum class Access { hash, dense };

template<class G, class F>
auto with_queue(const G& g, Access access, F&& run) {
    if (access == Access::dense) {
        DenseFastHeapDict<Vertex, GraphPriority> q(g.size());
        return run(q);
    }
    if (access != Access::hash) throw std::invalid_argument("invalid access policy");
    FastHeapDict<Vertex, GraphPriority> q;
    return run(q);
}

template<class G>
ShortestPaths dijkstra(const G& g, Vertex source, Access access = Access::hash) {
    return with_queue(g, access, [&](auto& q) { return algorithms::dijkstra(g, source, q); });
}

template<class G>
SpanningForest prim(const G& g, Access access = Access::hash) {
    return with_queue(g, access, [&](auto& q) { return algorithms::prim(g, q); });
}

template<class G>
PathResult astar(const G& g, Vertex source, Vertex goal, const std::vector<Cost>& heuristic = {},
                 Access access = Access::hash) {
    // An omitted heuristic selects the zero lower bound.
    if (heuristic.empty()) {
        const std::vector<Cost> zero(g.size(), 0);
        return with_queue(g, access, [&](auto& q) { return algorithms::astar(g, source, goal, zero, q); });
    }
    return with_queue(g, access, [&](auto& q) { return algorithms::astar(g, source, goal, heuristic, q); });
}

template<bool Backward, bool Dense = false>
class Planner {
    using Queue = std::conditional_t<Dense, DenseFastHeapDict<Vertex, DynamicPriority>,
                                    FastHeapDict<Vertex, DynamicPriority>>;
    // The borrowed queue must outlive the search instance.
    std::unique_ptr<Queue> queue_;
    algorithms::IncrementalSearch<Queue, Backward> search_;

    static std::unique_ptr<Queue> make_queue(std::size_t n) {
        if constexpr (Dense) return std::make_unique<Queue>(n);
        else return std::make_unique<Queue>();
    }

public:
    Planner(DynamicGraph g, Vertex source, Vertex goal, const std::vector<Cost>& coordinates = {})
        : queue_(make_queue(g.size())),
          search_(std::move(g), source, goal, *queue_, algorithms::LineMetric(coordinates)) {}

    Planner(const Planner&) = delete;
    Planner& operator=(const Planner&) = delete;
    Vertex source() const noexcept { return search_.source(); }
    Vertex goal() const noexcept { return search_.goal(); }
    bool set_arc(Vertex u, Vertex v, std::optional<Cost> weight) { return search_.set_arc(u, v, weight); }
    void move_start(Vertex u) requires Backward { search_.move_start(u); }
    Cost repair_distance() { return search_.repair_distance(); }
    PathResult repair() { return search_.repair(); }
    PathResult path() const { return search_.path(); }
    bool check_invariants() { return search_.check_invariants(); }
};

using LPAStar = Planner<false>;
using DenseLPAStar = Planner<false, true>;
using DStarLite = Planner<true>;
using DenseDStarLite = Planner<true, true>;
}
