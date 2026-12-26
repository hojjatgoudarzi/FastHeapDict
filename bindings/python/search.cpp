// Author = Hojjat T. Goudarzi
#include <pybind11/pybind11.h>
#include <pybind11/stl.h>
#include <pybind11/stl/filesystem.h>
#include <fastheapdict/search.hpp>
#include <fastheapdict/io/graph_loaders.hpp>
#include <filesystem>
#include <fstream>
#include <tuple>

namespace py = pybind11;
namespace s = fastheapdict::search;
namespace g = fastheapdict::graph;
namespace io = fastheapdict::io;

static s::Access access_policy(const std::string& access) {
    if (access == "hash") return s::Access::hash;
    if (access == "dense") return s::Access::dense;
    throw py::value_error("access must be 'hash' or 'dense'");
}

static std::ifstream open_file(const std::filesystem::path& path) {
    std::ifstream stream(path);
    if (!stream) throw py::value_error("cannot open graph file");
    return stream;
}

template<class Row>
auto edges(const Row& row) {
    std::vector<std::pair<g::Vertex, g::Cost>> out;
    out.reserve(row.size());
    for (auto e : row) out.emplace_back(e.to, e.weight);
    return out;
}

template<class G>
void bind_static(py::module_& m) {
    m.def("dijkstra", [](const G& graph, g::Vertex source, const std::string& access) {
        return s::dijkstra(graph, source, access_policy(access));
    }, py::arg("graph"), py::arg("source"), py::kw_only(), py::arg("access") = "hash");
    m.def("prim", [](const G& graph, const std::string& access) {
        return s::prim(graph, access_policy(access));
    }, py::arg("graph"), py::kw_only(), py::arg("access") = "hash");
    m.def("astar", [](const G& graph, g::Vertex source, g::Vertex goal,
                      const std::vector<g::Cost>& heuristic, const std::string& access) {
        return s::astar(graph, source, goal, heuristic, access_policy(access));
    }, py::arg("graph"), py::arg("source"), py::arg("goal"),
       py::arg("heuristic") = std::vector<g::Cost>{}, py::kw_only(), py::arg("access") = "hash");
}

template<class P, bool Backward>
void bind_planner(py::module_& m, const char* name) {
    py::class_<P> c(m, name);
    c.def(py::init<g::DynamicGraph, g::Vertex, g::Vertex, const std::vector<g::Cost>&>(),
          py::arg("graph"), py::arg("source"), py::arg("goal"),
          py::arg("coordinates") = std::vector<g::Cost>{})
     .def_property_readonly("source", &P::source)
     .def_property_readonly("goal", &P::goal)
     .def("set_arc", &P::set_arc, py::arg("u"), py::arg("v"), py::arg("weight"))
     .def("repair", &P::repair)
     .def("repair_distance", &P::repair_distance)
     .def("path", &P::path)
     .def("check_invariants", &P::check_invariants);
    if constexpr (Backward) c.def("move_start", &P::move_start, py::arg("source"));
}

void bind_search(py::module_& m) {
    m.attr("INFINITY") = py::int_(g::infinity);
    m.attr("NO_VERTEX") = py::int_(g::no_vertex);
    py::class_<s::PathResult>(m, "PathResult")
        .def_readonly("distance", &s::PathResult::distance)
        .def_readonly("path", &s::PathResult::path)
        .def_property_readonly("reachable", [](const s::PathResult& p) { return p.distance != g::infinity; });
    py::class_<s::ShortestPaths>(m, "ShortestPaths")
        .def_readonly("distance", &s::ShortestPaths::distance)
        .def_readonly("parent", &s::ShortestPaths::parent);
    py::class_<s::SpanningForest>(m, "SpanningForest")
        .def_readonly("total_weight", &s::SpanningForest::total_weight)
        .def_readonly("components", &s::SpanningForest::components)
        .def_readonly("parent", &s::SpanningForest::parent);
    py::class_<g::WeightedGraph>(m, "Graph")
        .def(py::init<std::size_t, bool>(), py::arg("vertices"), py::arg("directed") = false)
        .def("add_edge", &g::WeightedGraph::add_edge, py::arg("u"), py::arg("v"), py::arg("weight"))
        .def("neighbors", [](const g::WeightedGraph& graph, g::Vertex u) { return edges(graph.neighbors(u)); })
        .def_property_readonly("directed", &g::WeightedGraph::directed)
        .def("__len__", &g::WeightedGraph::size);
    py::class_<g::CSRGraph>(m, "CSRGraph")
        .def(py::init([](std::size_t n, const std::vector<std::tuple<g::Vertex, g::Vertex, g::Cost>>& input, bool directed) {
            std::vector<g::Arc> arcs;
            arcs.reserve(input.size());
            for (auto [u,v,w] : input) arcs.push_back({u,v,w});
            return g::CSRGraph(n, arcs, directed);
        }), py::arg("vertices"), py::arg("edges"), py::arg("directed") = true)
        .def("neighbors", [](const g::CSRGraph& graph, g::Vertex u) { return edges(graph.neighbors(u)); })
        .def_property_readonly("directed", &g::CSRGraph::directed)
        .def_property_readonly("arcs", &g::CSRGraph::arcs)
        .def("__len__", &g::CSRGraph::size);
    py::class_<g::DynamicGraph>(m, "DynamicGraph")
        .def(py::init<std::size_t>(), py::arg("vertices"))
        .def("set_arc", &g::DynamicGraph::set_arc, py::arg("u"), py::arg("v"), py::arg("weight"))
        .def("cost", &g::DynamicGraph::cost)
        .def("successors", [](const g::DynamicGraph& graph, g::Vertex u) { return edges(graph.successors(u)); })
        .def("predecessors", [](const g::DynamicGraph& graph, g::Vertex u) { return edges(graph.predecessors(u)); })
        .def_property_readonly("arcs", &g::DynamicGraph::arcs)
        .def("check_invariants", &g::DynamicGraph::check_invariants)
        .def("__len__", &g::DynamicGraph::size);
    bind_static<g::WeightedGraph>(m);
    bind_static<g::CSRGraph>(m);
    bind_planner<s::LPAStar, false>(m, "LPAStar");
    bind_planner<s::DenseLPAStar, false>(m, "DenseLPAStar");
    bind_planner<s::DStarLite, true>(m, "DStarLite");
    bind_planner<s::DenseDStarLite, true>(m, "DenseDStarLite");
    m.def("load_dimacs", [](const std::filesystem::path& path) {
        auto in = open_file(path);
        return io::dimacs_graph(in).graph;
    }, py::arg("path"));
    m.def("load_pbbs", [](const std::filesystem::path& path, std::size_t n, unsigned scale) {
        auto in = open_file(path);
        return io::pbbs_weighted(in, n, scale).graph;
    }, py::arg("path"), py::arg("vertices"), py::arg("scale"));
    m.def("to_dynamic", &io::to_dynamic_strict, py::arg("graph"));
}
