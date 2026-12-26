// Author = Hojjat T. Goudarzi
#pragma once
#include <cstdint>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <vector>

namespace fastheapdict::graph {
using Vertex=std::uint32_t;
using Cost=std::uint64_t;
inline constexpr Vertex no_vertex=std::numeric_limits<Vertex>::max();
inline constexpr Cost infinity=std::numeric_limits<Cost>::max();
struct Edge {Vertex to;Cost weight;};

// Validated in-memory adjacency graph for native correctness studies. The
// final large-dataset path will add CSR and format-specific loaders.
class WeightedGraph {
    std::vector<std::vector<Edge>> adj_;
    bool directed_;
    static std::size_t checked(std::size_t n){
        if(n>no_vertex)throw std::length_error("vertex index limit");
        return n;
    }
public:
    explicit WeightedGraph(std::size_t n,bool directed=false):adj_(checked(n)),directed_(directed){}
    std::size_t size()const noexcept{return adj_.size();}
    bool directed()const noexcept{return directed_;}
    void add_edge(Vertex u,Vertex v,Cost w){
        if(u>=size()||v>=size())throw std::out_of_range("vertex outside graph");
        // Reserve infinity as unreachable. This sufficient bound ensures
        // simple path and MST/forest totals fit; document the conservative domain.
        const auto n=size()?size():1;
        if(w>(infinity-1)/n)throw std::overflow_error("edge weight outside safe integer bound");
        adj_[u].push_back({v,w});
        if(!directed_&&u!=v){
            try{adj_[v].push_back({u,w});}
            catch(...){adj_[u].pop_back();throw;}
        }
    }
    const std::vector<Edge>& neighbors(Vertex v)const{return adj_.at(v);}
};
inline Cost add_saturating(Cost a,Cost b)noexcept{
    return a==infinity||b>=infinity-a?infinity:a+b;
}
}
