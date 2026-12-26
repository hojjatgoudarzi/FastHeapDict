// Author = Hojjat T. Goudarzi
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <fastheapdict/search.hpp>
#include <cassert>
#include <iostream>
namespace f = fastheapdict;
namespace s = f::search;
namespace g = f::graph;

int main() {
    g::WeightedGraph graph(5);
    graph.add_edge(0,1,2); graph.add_edge(1,2,3);
    graph.add_edge(0,2,9); graph.add_edge(2,3,1);
    for (auto access : {s::Access::hash,s::Access::dense}) {
        const auto d = s::dijkstra(graph,0,access);
        assert((d.distance == std::vector<g::Cost>{0,2,5,6,g::infinity}));
        const auto p = s::prim(graph,access);
        assert(p.total_weight == 6 && p.components == 2);
        const auto a = s::astar(graph,0,3,{4,3,1,0,0},access);
        assert(a.distance == 6 && (a.path == std::vector<g::Vertex>{0,1,2,3}));
    }
    g::DynamicGraph dg(4);
    dg.set_arc(0,1,2); dg.set_arc(1,3,3); dg.set_arc(0,2,4); dg.set_arc(2,3,4);
    s::LPAStar lpa(dg,0,3);
    s::DenseLPAStar dense_lpa(dg,0,3);
    s::DStarLite ds(dg,0,3);
    s::DenseDStarLite dense_ds(dg,0,3);
    auto update = [](auto& planner) {
        assert(planner.repair().distance == 5);
        assert(planner.set_arc(1,3,std::nullopt));
        assert(planner.repair().distance == 8);
        assert(planner.check_invariants());
    };
    update(lpa); update(dense_lpa); update(ds); update(dense_ds);
    ds.move_start(2); dense_ds.move_start(2);
    assert(ds.repair().distance == 4 && dense_ds.repair().distance == 4);
    std::cout << "PASS native search API\n";
}
