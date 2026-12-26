// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/graph/weighted_graph.hpp>
#include <algorithm>
#include <optional>

namespace fastheapdict::graph {
// Fixed vertex universe, directed, simple graph. Only strictly positive
// weights: zero-cost cycles require additional incremental-search treatment.
// Each arc is represented in both sorted forward and reverse adjacency lists.
class DynamicGraph {
    using Row=std::vector<Edge>;
    std::vector<Row> out_,in_;
    std::size_t arcs_=0;
    static std::size_t checked_size(std::size_t n){
        if(n>no_vertex)throw std::length_error("dynamic graph vertex limit");
        return n;
    }
    static auto locate(Row& row,Vertex v){
        return std::lower_bound(row.begin(),row.end(),v,[](Edge e,Vertex x){return e.to<x;});
    }
    static auto locate(const Row& row,Vertex v){
        return std::lower_bound(row.begin(),row.end(),v,[](Edge e,Vertex x){return e.to<x;});
    }
public:
    explicit DynamicGraph(std::size_t n):out_(checked_size(n)),in_(n){}
    std::size_t size()const noexcept{return out_.size();}
    std::size_t arcs()const noexcept{return arcs_;}
    void validate(Vertex v)const{
        if(v>=size())throw std::out_of_range("dynamic graph vertex");
    }
    void validate_arc(Vertex u,Vertex v,std::optional<Cost> cost)const{
        validate(u);validate(v);
        if(u==v)throw std::invalid_argument("self arcs unsupported");
        if(cost&&(*cost==0||*cost>(infinity-1)/size()))
            throw std::invalid_argument("dynamic costs must be positive and safely bounded");
    }
    const Row& successors(Vertex u)const{return out_.at(u);}
    const Row& predecessors(Vertex u)const{return in_.at(u);}
    std::optional<Cost> cost(Vertex u,Vertex v)const{
        validate(u);validate(v);
        const auto& row=out_[u];auto it=locate(row,v);
        if(it==row.end()||it->to!=v)return std::nullopt;
        return it->weight;
    }
    // Nullopt deletes an arc; same weight and missing deletion are no-ops.
    // Reserve BOTH rows before insertion. Edge is a trivial value type.
    bool set_arc(Vertex u,Vertex v,std::optional<Cost> weight){
        validate_arc(u,v,weight);
        auto& a=out_[u];auto& b=in_[v];
        const auto ia=static_cast<std::size_t>(locate(a,v)-a.begin());
        const auto ib=static_cast<std::size_t>(locate(b,u)-b.begin());
        const bool exists=ia<a.size()&&a[ia].to==v;
        if(exists){
            if(!weight){a.erase(a.begin()+ia);b.erase(b.begin()+ib);--arcs_;return true;}
            if(a[ia].weight==*weight)return false;
            a[ia].weight=b[ib].weight=*weight;return true;
        }
        if(!weight)return false;
        // Geometric reservation avoids a new allocation per insertion.
        auto prepare=[](Row& r){
            if(r.size()==r.max_size())throw std::length_error("adjacency row limit");
            if(r.size()==r.capacity()){
                const auto c=r.capacity(),m=r.max_size();
                r.reserve(c>m/2?m:std::max<std::size_t>(1,2*c));
            }
        };
        if(arcs_==std::numeric_limits<std::size_t>::max())throw std::length_error("arc count limit");
        prepare(a);prepare(b);
        a.insert(a.begin()+ia,Edge{v,*weight});
        b.insert(b.begin()+ib,Edge{u,*weight});
        ++arcs_;return true;
    }
    bool check_invariants()const{
        std::size_t count=0,reverse_count=0;
        for(std::size_t i=0;i<size();++i){
            Vertex prev=no_vertex;
            for(auto e:out_[i]){
                if(e.to>=size()||e.to==i||e.weight==0||e.weight>(infinity-1)/size()||
                   (prev!=no_vertex&&prev>=e.to))return false;
                prev=e.to;++count;
                auto it=locate(in_[e.to],static_cast<Vertex>(i));
                if(it==in_[e.to].end()||it->to!=i||it->weight!=e.weight)return false;
            }
            prev=no_vertex;
            for(auto e:in_[i]){
                if(e.to>=size()||(prev!=no_vertex&&prev>=e.to))return false;
                prev=e.to;++reverse_count;
            }
        }
        return count==arcs_&&reverse_count==arcs_;
    }
};
}
