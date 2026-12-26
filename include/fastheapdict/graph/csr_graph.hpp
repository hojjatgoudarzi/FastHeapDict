// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/graph/weighted_graph.hpp>
#include <span>
#include <limits>
namespace fastheapdict::graph {
struct Arc {Vertex from,to;Cost weight;};

// Immutable compressed sparse rows. Preserve input order within each row,
// duplicates and self arcs. Undirected input is listed once per edge.
class CSRGraph {
    std::vector<std::size_t> offsets_;
    std::vector<Edge> edges_;
    bool directed_;
public:
    CSRGraph(std::size_t n,std::span<const Arc> arcs,bool directed=true):directed_(directed){
        if(n>no_vertex||n==std::numeric_limits<std::size_t>::max())throw std::length_error("CSR vertex limit");
        offsets_.assign(n+1,0);
        auto add=[&](Vertex u){
            if(offsets_[static_cast<std::size_t>(u)+1]==std::numeric_limits<std::size_t>::max())
                throw std::length_error("CSR degree overflow");
            ++offsets_[static_cast<std::size_t>(u)+1];
        };
        for(auto e:arcs){
            if(e.from>=n||e.to>=n)throw std::out_of_range("CSR endpoint");
            if(e.weight>(infinity-1)/n)throw std::overflow_error("CSR edge weight limit");
            add(e.from);if(!directed&&e.from!=e.to)add(e.to);
        }
        for(std::size_t i=1;i<=n;++i){
            if(offsets_[i]>edges_.max_size()-offsets_[i-1])throw std::length_error("CSR arc limit");
            offsets_[i]+=offsets_[i-1];
        }
        edges_.resize(offsets_.back());
        auto cursor=offsets_;
        for(auto e:arcs){
            edges_[cursor[e.from]++]={e.to,e.weight};
            if(!directed&&e.from!=e.to)edges_[cursor[e.to]++]={e.from,e.weight};
        }
    }
    std::size_t size()const noexcept{return offsets_.size()-1;}
    std::size_t arcs()const noexcept{return edges_.size();}
    bool directed()const noexcept{return directed_;}
    std::span<const Edge> neighbors(Vertex v)const{
        if(v>=size())throw std::out_of_range("CSR vertex");
        return std::span<const Edge>(edges_).subspan(offsets_[v],offsets_[static_cast<std::size_t>(v)+1]-offsets_[v]);
    }
};
}
