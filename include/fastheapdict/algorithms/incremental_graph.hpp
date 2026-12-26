// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/graph/dynamic_graph.hpp>
#include <fastheapdict/algorithms/static_graph.hpp>
#include <optional>
#include <utility>

namespace fastheapdict::algorithms {
using graph::DynamicGraph;

// Exact lexicographic representation (high word, low word, second key, ID).
// The first mathematical key is m+h+km; finite sums can exceed uint64_t.
// High word 3 represents infinity; finite sums of three uint64 values have
// high word at most 2. ID breaks ties, but is NOT part of the stop condition.
using DynamicPriority=std::array<Cost,4>;
inline DynamicPriority incremental_key(Cost m,Cost h,Cost km,Vertex u)noexcept{
    if(m==infinity)return {3,0,infinity,u};
    Cost low=m,hi=0;
    auto add=[&](Cost x){const auto before=low;low+=x;if(low<before)++hi;};
    add(h);add(km);return {hi,low,m,u};
}
inline bool key_less(const DynamicPriority& a,const DynamicPriority& b)noexcept{
    for(std::size_t i=0;i<3;++i){if(a[i]!=b[i])return a[i]<b[i];}
    return false;
}
struct IncrementalCounts {
    std::uint64_t upserts=0,erase_requests=0,erased=0,peeks=0,pops=0,
                  expansions=0,rekeys=0,changed_arcs=0,moves=0,rhs_scans=0;
    std::size_t peak_open=0;
    bool operator==(const IncrementalCounts&)const=default;
};

// Optional immutable 1D metric. Every accepted edge cost dominates the
// metric distance, guaranteeing consistency for every future start/goal.
// An empty coordinate vector selects the zero heuristic. No oracle heuristic.
class LineMetric {
    std::vector<Cost> x_;
public:
    explicit LineMetric(std::vector<Cost> x={}):x_(std::move(x)){}
    void validate_size(std::size_t n)const{
        if(!x_.empty()&&x_.size()!=n)throw std::invalid_argument("metric size");
        for(auto x:x_)if(x==infinity)throw std::invalid_argument("nonfinite metric coordinate");
    }
    Cost distance(Vertex a,Vertex b)const noexcept{
        if(x_.empty())return 0;
        return x_[a]>=x_[b]?x_[a]-x_[b]:x_[b]-x_[a];
    }
    void validate_arc(Vertex u,Vertex v,std::optional<Cost> c)const{
        if(c&&*c<distance(u,v))throw std::invalid_argument("arc violates consistent metric");
    }
};

// Backward=false: LPA*, fixed source and goal, predecessor rhs.
// Backward=true: D* Lite, fixed goal and movable start, successor rhs.
// One shared queue contract and repair body, no per-backend algorithm changes.
// References to the queue must remain exclusive for the planner lifetime.
// On unexpected exceptions during mutation/repair, discard the planner.
template<class Q,bool Backward,bool Instrument=false>
class IncrementalSearch {
    DynamicGraph graph_;
    Q& queue_;
    LineMetric metric_;
    Vertex source_,goal_;
    Cost km_=0;
    std::vector<Cost> g_,rhs_;
    bool solved_=false,healthy_=true;
    IncrementalCounts counts_;
    Vertex root()const noexcept{return Backward?goal_:source_;}
    Vertex target()const noexcept{return Backward?source_:goal_;}
    void tick(std::uint64_t IncrementalCounts::*f)noexcept{
        if constexpr(Instrument)++(counts_.*f);
    }
    void peak()noexcept{
        if constexpr(Instrument)counts_.peak_open=std::max(counts_.peak_open,queue_.size());
    }
    void ensure_healthy()const{if(!healthy_)throw std::logic_error("discard failed planner");}
    const auto& dependencies(Vertex u)const{
        if constexpr(Backward)return graph_.successors(u);
        else return graph_.predecessors(u);
    }
    const auto& affected(Vertex u)const{
        if constexpr(Backward)return graph_.predecessors(u);
        else return graph_.successors(u);
    }
    Cost rhs_value(Vertex u,bool track){
        if(u==root())return 0;
        Cost best=infinity;
        for(auto e:dependencies(u)){
            if(track)tick(&IncrementalCounts::rhs_scans);
            best=std::min(best,add_saturating(g_[e.to],e.weight));
        }
        return best;
    }
    DynamicPriority key(Vertex u)const noexcept{
        const auto m=std::min(g_[u],rhs_[u]);
        return incremental_key(m,metric_.distance(u,target()),km_,u);
    }
    void put(Vertex u,DynamicPriority p){
        queue_.insert_or_assign(u,p);tick(&IncrementalCounts::upserts);peak();
    }
    void refresh(Vertex u){
        rhs_[u]=rhs_value(u,true);
        if(g_[u]!=rhs_[u])put(u,key(u));
        else{
            tick(&IncrementalCounts::erase_requests);
            if(queue_.erase(u))tick(&IncrementalCounts::erased);
        }
    }
public:
    IncrementalSearch(DynamicGraph graph,Vertex source,Vertex goal,Q& queue,LineMetric metric=LineMetric{})
        :graph_(std::move(graph)),queue_(queue),metric_(std::move(metric)),source_(source),goal_(goal),
         g_(graph_.size(),infinity),rhs_(graph_.size(),infinity){
        require_empty(queue_);graph_.validate(source);graph_.validate(goal);
        metric_.validate_size(graph_.size());
        for(std::size_t u=0;u<graph_.size();++u)
            for(auto e:graph_.successors(static_cast<Vertex>(u)))metric_.validate_arc(static_cast<Vertex>(u),e.to,e.weight);
        rhs_[root()]=0;put(root(),key(root()));
    }
    IncrementalSearch(const IncrementalSearch&)=delete;
    IncrementalSearch& operator=(const IncrementalSearch&)=delete;
    const DynamicGraph& graph()const noexcept{return graph_;}
    Vertex source()const noexcept{return source_;}
    Vertex goal()const noexcept{return goal_;}
    Cost km()const noexcept{return km_;}
    IncrementalCounts counts()const noexcept{return counts_;}
    bool set_arc(Vertex u,Vertex v,std::optional<Cost> weight){
        ensure_healthy();graph_.validate_arc(u,v,weight);metric_.validate_arc(u,v,weight);
        // Validate before mutation. Graph changes are reflected only in the
        // rhs at the incident head (forward) or tail (backward).
        try{
            if(!graph_.set_arc(u,v,weight))return false;
            solved_=false;tick(&IncrementalCounts::changed_arcs);
            refresh(Backward?u:v);return true;
        }catch(...){healthy_=false;throw;}
    }
    void move_start(Vertex u) requires Backward {
        ensure_healthy();graph_.validate(u);
        if(u==source_)return;
        const auto delta=metric_.distance(source_,u);
        if(delta>=infinity-km_)throw std::overflow_error("D* Lite km limit; reinitialize planner");
        km_+=delta;source_=u;solved_=false;tick(&IncrementalCounts::moves);
        // Do not eagerly relabel the whole open list. Metric triangle inequality
        // ensures old keys are lower bounds until the lazy rekey in repair.
    }
    Cost repair_distance(){
        ensure_healthy();
        try{
            while(!queue_.empty()){
                const auto [u,old]=queue_.peek();tick(&IncrementalCounts::peeks);
                if(!key_less(old,key(target()))&&rhs_[target()]==g_[target()])break;
                const auto item=queue_.pop();tick(&IncrementalCounts::pops);
                if(item.first!=u||item.second!=old)throw std::logic_error("queue peek/pop mismatch");
                const auto current=key(u);
                if(key_less(old,current)){
                    put(u,current);tick(&IncrementalCounts::rekeys);
                }else if(g_[u]>rhs_[u]){
                    g_[u]=rhs_[u];tick(&IncrementalCounts::expansions);
                    for(auto e:affected(u))refresh(e.to);
                }else{
                    if(g_[u]==rhs_[u])throw std::logic_error("consistent vertex in open list");
                    g_[u]=infinity;tick(&IncrementalCounts::expansions);
                    refresh(u);
                    for(auto e:affected(u))refresh(e.to);
                }
            }
            if(g_[target()]!=rhs_[target()])throw std::logic_error("inconsistent target after repair");
            solved_=true;return g_[target()];
        }catch(...){healthy_=false;throw;}
    }
    PathResult path()const{
        ensure_healthy();if(!solved_)throw std::logic_error("repair required before path");
        const Cost distance=g_[target()];
        if(distance==infinity)return {};
        PathResult result{distance,{target()}};
        Vertex u=target();
        // Positive weights force strictly decreasing labels along this chain.
        while(u!=root()){
            Vertex next=no_vertex;Cost best=infinity;
            for(auto e:dependencies(u)){
                const auto value=add_saturating(g_[e.to],e.weight);
                if(value<best){best=value;next=e.to;}
            }
            if(next==no_vertex||best!=g_[u]||g_[next]>=g_[u]||result.path.size()>=graph_.size())
                throw std::logic_error("invalid repaired path");
            result.path.push_back(next);u=next;
        }
        if constexpr(!Backward)std::reverse(result.path.begin(),result.path.end());
        return result;
    }
    PathResult repair(){repair_distance();return path();}
    // Expensive diagnostics only; not part of timing.
    bool check_invariants(){
        ensure_healthy();if(!graph_.check_invariants())return false;
        std::size_t n=0;
        for(std::size_t i=0;i<graph_.size();++i){
            const auto u=static_cast<Vertex>(i);
            if(rhs_[u]!=rhs_value(u,false))return false;
            if(g_[u]!=rhs_[u]){
                if(!queue_.contains(u))return false;
                const auto& p=queue_.priority(u);
                if(p[3]!=u||key_less(key(u),p))return false;
                if constexpr(!Backward)if(p!=key(u))return false;
                ++n;
            }else if(queue_.contains(u))return false;
        }
        return n==queue_.size();
    }
};
template<class Q,bool Instrument=false>
using LifelongPlanningAStar=IncrementalSearch<Q,false,Instrument>;
template<class Q,bool Instrument=false>
using DStarLite=IncrementalSearch<Q,true,Instrument>;
}
