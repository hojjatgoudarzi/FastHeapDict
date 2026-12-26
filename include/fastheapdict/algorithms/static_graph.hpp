// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/graph/weighted_graph.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>
#include <stdexcept>

namespace fastheapdict::algorithms {
using graph::Vertex;
using graph::Cost;
using graph::WeightedGraph;
using graph::no_vertex;
using graph::infinity;
using graph::add_saturating;
using GraphPriority=std::array<Cost,3>;
struct ShortestPaths {std::vector<Cost> distance;std::vector<Vertex> parent;};
struct PathResult {Cost distance=infinity;std::vector<Vertex> path;};
struct SpanningForest {Cost total_weight=0;std::vector<Vertex> parent;std::size_t components=0;};

template<class Q> void require_empty(const Q& q){if(!q.empty())throw std::invalid_argument("queue must start empty");}
template<class G> inline void validate_vertex(const G& g,Vertex u){if(u>=g.size())throw std::out_of_range("vertex outside graph");}

// Same graph representation, tie order and relaxation path for every queue.
// All mutable and lazy adapters expose insert_or_assign and logical pop.
template<class Q,class G> ShortestPaths dijkstra(const G& g,Vertex source,Q& q){
    require_empty(q);validate_vertex(g,source);
    ShortestPaths result{std::vector<Cost>(g.size(),infinity),std::vector<Vertex>(g.size(),no_vertex)};
    std::vector<bool> settled(g.size(),false);
    result.distance[source]=0;q.insert(source,GraphPriority{0,0,source});
    while(!q.empty()){
        const auto [u,p]=q.pop();(void)p;
        settled[u]=true;
        for(auto e:g.neighbors(u)){
            if(settled[e.to])continue;
            const auto next=add_saturating(result.distance[u],e.weight);
            if(next<result.distance[e.to]){
                result.distance[e.to]=next;result.parent[e.to]=u;
                q.insert_or_assign(e.to,GraphPriority{next,0,e.to});
            }
        }
    }
    return result;
}

template<class Q,class G> SpanningForest prim(const G& g,Q& q){
    require_empty(q);if(g.directed())throw std::invalid_argument("Prim requires undirected graph");
    SpanningForest result{0,std::vector<Vertex>(g.size(),no_vertex),0};
    std::vector<Cost> best(g.size(),infinity);std::vector<bool> settled(g.size(),false);
    for(std::size_t r=0;r<g.size();++r){
        if(settled[r])continue;
        ++result.components;auto root=static_cast<Vertex>(r);
        best[root]=0;q.insert(root,GraphPriority{0,0,root});
        while(!q.empty()){
            const auto [u,p]=q.pop();(void)p;
            settled[u]=true;result.total_weight=add_saturating(result.total_weight,best[u]);
            for(auto e:g.neighbors(u)){
                if(!settled[e.to]&&e.weight<best[e.to]){
                    best[e.to]=e.weight;result.parent[e.to]=u;
                    q.insert_or_assign(e.to,GraphPriority{e.weight,0,e.to});
                }
            }
        }
    }
    if(result.total_weight==infinity)throw std::overflow_error("forest weight overflow");
    return result;
}

template<class G> inline void validate_heuristic(const G& g,Vertex goal,const std::vector<Cost>& h){
    validate_vertex(g,goal);
    if(h.size()!=g.size()||h[goal]!=0)throw std::invalid_argument("heuristic size or goal value");
    for(std::size_t i=0;i<g.size();++i){
        if(h[i]==infinity)throw std::invalid_argument("nonfinite heuristic");
        for(auto e:g.neighbors(static_cast<Vertex>(i)))
            if(h[i]>add_saturating(e.weight,h[e.to]))throw std::invalid_argument("inconsistent heuristic");
    }
}
// With consistency and h(goal)=0, no reopen needed. The queue may be left
// nonempty by early termination; clear is part of this API's contract.
template<class Q,class G> PathResult astar(const G& g,Vertex source,Vertex goal,
                                   const std::vector<Cost>& h,Q& q){
    require_empty(q);validate_vertex(g,source);validate_heuristic(g,goal,h);
    std::vector<Cost> d(g.size(),infinity);
    std::vector<Vertex> parent(g.size(),no_vertex);
    std::vector<bool> settled(g.size(),false);
    d[source]=0;q.insert(source,GraphPriority{h[source],0,source});
    while(!q.empty()){
        const auto [u,p]=q.pop();(void)p;
        if(u==goal){
            PathResult out;out.distance=d[u];
            for(Vertex v=u;v!=no_vertex;v=parent[v])out.path.push_back(v);
            std::reverse(out.path.begin(),out.path.end());q.clear();return out;
        }
        settled[u]=true;
        for(auto e:g.neighbors(u)){
            if(settled[e.to])continue;
            auto next=add_saturating(d[u],e.weight);
            if(next<d[e.to]){
                d[e.to]=next;parent[e.to]=u;
                q.insert_or_assign(e.to,GraphPriority{add_saturating(next,h[e.to]),next,e.to});
            }
        }
    }
    return {};
}
}
