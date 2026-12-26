// Author = Hojjat T. Goudarzi
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <fastheapdict/fastheapdict.hpp>
#include <fastheapdict/io/graph_loaders.hpp>
#include <fastheapdict/algorithms/incremental_graph.hpp>
#include <fstream>
#include <filesystem>
#include <iostream>
namespace io=fastheapdict::io;
namespace a=fastheapdict::algorithms;
using K=a::Vertex;using C=a::Cost;using P=a::GraphPriority;
using a::infinity;
std::ifstream fixture(const std::filesystem::path& p){std::ifstream f(p);assert(f);return f;}
template<class F>void reject(F f){try{f();assert(false);}catch(const std::exception&){}}
template<class F>void invalid(const char* s,F f){std::istringstream stream(s);reject([&]{f(stream);});}
void dimacs(const std::filesystem::path& fixtures){
    auto f=fixture(fixtures/"tiny.gr");auto p=io::dimacs_graph(f);
    assert(p.graph.directed()&&p.graph.size()==6&&p.input_arcs==8&&p.graph.arcs()==8);
    assert(p.graph.neighbors(0).size()==3&&p.graph.neighbors(5).empty());
    fastheapdict::DenseFastHeapDict<K,P> q(6);
    auto d=a::dijkstra(p.graph,0,q);
    assert((d.distance==std::vector<C>{0,3,3,10,11,infinity}));
    auto astar=a::astar(p.graph,0,4,{0,0,0,0,0,0},q);
    assert(astar.distance==11&&astar.path.front()==0&&astar.path.back()==4);
    reject([&]{a::prim(p.graph,q);});reject([&]{io::to_dynamic_strict(p.graph);});
    auto c=fixture(fixtures/"tiny.co");auto xy=io::dimacs_coordinates(c,6);
    assert(xy.size()==6&&xy[0].first==-100&&xy[5].first==-800);
    for(auto s:{"a 1 2 1\n","p sp 2 1\n","p sp 2 0\na 1 2 1\n","p sp 2 1\na 0 2 1\n",
                "p sp 2 1\na 1 3 1\n","p sp 2 1\na 1 2 -1\n","p sp 2 1\na 1 2 18446744073709551615\n",
                "p sp 2 1\na 1 2 1 junk\n","p sp 2 1\np sp 2 1\na 1 2 1\n","p sp 2 1\na 1 2 1.5\n",
                "p sp 30000001 0\n","p sp 2 70000001\n"})
        invalid(s,[](auto& in){io::dimacs_graph(in);});
    for(auto s:{"p aux sp co 2\nv 1 0 0\n","p aux sp co 2\nv 1 0 0\nv 1 1 0\n",
                "p aux sp co 3\nv 1 0 0\nv 2 0 0\nv 3 0 0\n","p aux sp co 2\nv 1 0 0\nv 3 0 0\n"})
        invalid(s,[](auto& in){io::dimacs_coordinates(in,2);});
    std::istringstream empty("p sp 0 0\n");auto zero=io::dimacs_graph(empty);assert(zero.graph.size()==0);
    std::istringstream pos("p sp 3 2\na 1 2 2\na 2 3 3\n");
    auto pg=io::dimacs_graph(pos);assert(io::to_dynamic_strict(pg.graph).arcs()==2);
    std::istringstream dup("p sp 2 2\na 1 2 2\na 1 2 3\n");
    auto dg=io::dimacs_graph(dup);reject([&]{io::to_dynamic_strict(dg.graph);});
    std::istringstream z("p sp 2 1\na 1 2 0\n");
    auto zg=io::dimacs_graph(z);reject([&]{io::to_dynamic_strict(zg.graph);});
}
void pbbs(const std::filesystem::path& fixtures){
    auto f=fixture(fixtures/"tiny.pbbs");auto p=io::pbbs_weighted(f,6,2);
    assert(!p.graph.directed()&&p.graph.size()==6&&p.input_arcs==4&&p.graph.arcs()==8);
    fastheapdict::DenseFastHeapDict<K,P> q(6);
    auto m=a::prim(p.graph,q);assert(m.total_weight==327&&m.components==3);
    assert(io::fixed_cost("1.2300e-1",3)==123&&io::fixed_cost("+.25E+1",2)==250&&io::fixed_cost("0.000",0)==0);
    for(auto s:{"-0.01","nan","inf","1e","1e+","1e300","0.001","1.2.3","18446744073709551616","+"})
        reject([&]{io::fixed_cost(s,2);});
    for(auto s:{"EdgeArray 0 1 2","WeightedEdgeArray 0 1","WeightedEdgeArray 0 6 1",
                "WeightedEdgeArray 0 1 -1","WeightedEdgeArray 0 1 0.001"})
        invalid(s,[](auto& in){io::pbbs_weighted(in,6,2);});
}
void scenario_lengths(){
    for(const std::string s:{"0","-0","0.000","-.0",".5","1.","1.25","1e+2","1e-3",
                             "1e-323","2.2250738585072014e-308","1.7976931348623157e308",
                             "0e999999","0e-999999"}){
        assert(io::detail::valid_scenario_length(s));
#if defined(__APPLE__) || defined(__linux__)
        assert(io::detail::scenario_length_c_locale(s));
#endif
    }
    for(const std::string s:{"","+0","+1","-1","-1e-100","nan","inf","-inf","1e","1e+",
                             "1e309","1e-9999","-1e-9999","1e-324","1.2.3","1,2","0x1p2",
                             "1abc"," 1","1 ",".","-","--1","1e+-2"}){
        assert(!io::detail::valid_scenario_length(s));
#if defined(__APPLE__) || defined(__linux__)
        assert(!io::detail::scenario_length_c_locale(s));
#endif
    }
}
void movingai(const std::filesystem::path& fixtures){
    auto f=fixture(fixtures/"tiny.map");auto grid=io::movingai_map(f);
    assert(grid.width==5&&grid.height==4&&grid.open.size()==20&&!grid.passable(3,0));
    auto scen=fixture(fixtures/"tiny.scen");auto rows=io::movingai_scenarios(scen,grid,"tiny.map");assert(rows.size()==2);
    std::istringstream scientific("version 1\n0 tiny.map 5 4 0 0 4 3 7.00e+0\n");
    auto reference=io::movingai_scenarios(scientific,grid,"tiny.map");
    assert(reference.size()==1&&reference[0].reported_octile_length=="7.00e+0");
    for(const std::string s: {"+7","-1","1e309","1e-9999","7junk","0x1p2","1,2"}){
        std::istringstream malformed("version 1\n0 tiny.map 5 4 0 0 4 3 "+s+"\n");
        reject([&]{io::movingai_scenarios(malformed,grid,"tiny.map");});
    }
    auto p=io::grid_four_neighbor(grid);auto graph=io::to_dynamic_strict(p.graph);
    assert(graph.check_invariants()&&graph.arcs()==p.graph.arcs());
    fastheapdict::DenseFastHeapDict<K,P> q(grid.open.size());
    fastheapdict::DenseFastHeapDict<K,a::DynamicPriority> qd(grid.open.size());
    for(auto r:rows){
        const auto d=a::dijkstra(p.graph,r.source,q).distance[r.goal];
        a::DStarLite<decltype(qd)> planner(graph,r.source,r.goal,qd);
        assert(planner.repair_distance()==d);qd.clear();
    }
    assert(a::dijkstra(p.graph,0,q).distance[19]==7);
    for(auto s:{"type octile\nheight 1\nwidth 2\nmap\n.\n","type octile\nheight 1\nwidth 2\nmap\n.S\n",
                "type octile\nheight 1\nwidth 2\nmap\n..\n..\n","type octile\nheight 0\nwidth 2\nmap\n",
                "type octile\nheight 30000001\nwidth 9\nmap\n"})
        invalid(s,[](auto& in){io::movingai_map(in);});
    for(auto s:{"version 2\n","version 1\n0 other.map 5 4 0 0 4 3 7\n",
                "version 1\n0 tiny.map 4 4 0 0 4 3 7\n","version 1\n0 tiny.map 5 4 3 0 4 3 7\n",
                "version 1\n0 tiny.map 5 4 0 0 4 3 nan\n","version 1\n0 tiny.map 5 4 0 0 5 3 7\n"})
        invalid(s,[&](auto& in){io::movingai_scenarios(in,grid,"tiny.map");});
}
int main(int argc,char** argv){
    assert(argc==2);std::filesystem::path f=argv[1];dimacs(f);pbbs(f);scenario_lengths();movingai(f);
    std::cout<<"PASS DIMACS graph/coordinates, CSR static and dynamic checks, PBBS exact fixed point, MovingAI 4-neighbor fixtures, malformed input cases\n";
}
