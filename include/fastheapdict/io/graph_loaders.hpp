// Author = Hojjat T. Goudarzi
#pragma once
#include <fastheapdict/graph/csr_graph.hpp>
#include <fastheapdict/graph/dynamic_graph.hpp>
#include <charconv>
#include <istream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <cmath>
#include <locale>
#if defined(__APPLE__) || defined(__linux__)
#include <cerrno>
#include <cstdlib>
#include <limits>
#include <locale.h>
#endif
#ifdef __APPLE__
#include <xlocale.h>
#endif

namespace fastheapdict::io {
using graph::Vertex;using graph::Cost;using graph::Arc;using graph::CSRGraph;
using graph::DynamicGraph;using graph::infinity;using graph::no_vertex;

template<class T>T number(std::string_view token){
    T value{};
    const auto r=std::from_chars(token.data(),token.data()+token.size(),value);
    if(token.empty()||r.ec!=std::errc{}||r.ptr!=token.data()+token.size())
        throw std::runtime_error("invalid integer token: "+std::string(token));
    return value;
}
inline std::vector<std::string> fields(const std::string& line){
    std::istringstream input(line);std::vector<std::string> f;std::string token;
    while(input>>token)f.push_back(std::move(token));
    return f;
}
inline void no_io_error(std::istream& in){
    if(in.bad()||!in.eof())throw std::runtime_error("input stream failure");
}
inline void validate_n(std::size_t n,std::size_t max_vertices){
    if(n>no_vertex||n>max_vertices)throw std::length_error("vertex count limit");
}
struct LoadLimits{
    // Caller may opt into a bigger panel. This limit bounds raw input arcs,
    // not total RAM. Undirected CSR may expand to two arcs per input edge.
    std::size_t vertices=30'000'000,arcs=70'000'000;
};
struct ParsedGraph{
    CSRGraph graph;
    std::size_t input_arcs;
};
// DIMACS challenge 9: one-based vertices, exact header and arc count.
// This nonnegative integer algorithm subset rejects negative signed weights.
inline ParsedGraph dimacs_graph(std::istream& in,LoadLimits limits={}){
    std::vector<Arc> arcs;std::string line;std::size_t n=0,m=0;bool header=false;
    while(std::getline(in,line)){
        const auto f=fields(line);if(f.empty()||f[0]=="c")continue;
        if(f[0]=="p"){
            if(header||f.size()!=4||f[1]!="sp")throw std::runtime_error("invalid DIMACS graph header");
            n=number<std::size_t>(f[2]);m=number<std::size_t>(f[3]);
            validate_n(n,limits.vertices);if(m>limits.arcs)throw std::length_error("arc count limit");
            header=true;continue;
        }
        if(!header||f.size()!=4||f[0]!="a"||arcs.size()>=m)
            throw std::runtime_error("unexpected DIMACS arc record");
        const auto u=number<std::size_t>(f[1]),v=number<std::size_t>(f[2]);
        const auto w=number<Cost>(f[3]);
        if(u<1||u>n||v<1||v>n||w>(infinity-1)/n)throw std::runtime_error("DIMACS arc outside domain");
        arcs.push_back({static_cast<Vertex>(u-1),static_cast<Vertex>(v-1),w});
    }
    no_io_error(in);
    if(!header||arcs.size()!=m)throw std::runtime_error("DIMACS missing header or wrong arc count");
    return {CSRGraph(n,arcs,true),m};
}
using Coordinates=std::vector<std::pair<std::int64_t,std::int64_t>>;
inline Coordinates dimacs_coordinates(std::istream& in,std::size_t expected_n,LoadLimits limits={}){
    validate_n(expected_n,limits.vertices);
    Coordinates xy;std::vector<bool> seen;
    bool header=false;std::size_t count=0;std::string line;
    while(std::getline(in,line)){
        const auto f=fields(line);if(f.empty()||f[0]=="c")continue;
        if(f[0]=="p"){
            if(header||f.size()!=5||f[1]!="aux"||f[2]!="sp"||f[3]!="co"||
               number<std::size_t>(f[4])!=expected_n)throw std::runtime_error("invalid DIMACS coordinate header");
            xy.resize(expected_n);seen.resize(expected_n,false);header=true;continue;
        }
        if(!header||f.size()!=4||f[0]!="v")throw std::runtime_error("invalid coordinate record");
        auto id=number<std::size_t>(f[1]);
        if(id<1||id>expected_n||seen[id-1])throw std::runtime_error("invalid or duplicate coordinate ID");
        xy[id-1]={number<std::int64_t>(f[2]),number<std::int64_t>(f[3])};seen[id-1]=true;++count;
    }
    no_io_error(in);
    if(!header||count!=expected_n)throw std::runtime_error("missing coordinate records");
    return xy;
}

// Exact conversion of a nonnegative decimal/scientific token to units 10^-scale.
// Never silently round or reinterpret a floating-point PBBS weight.
inline Cost fixed_cost(std::string_view s,unsigned scale){
    if(scale>18||s.empty()||s.size()>256)throw std::invalid_argument("fixed-point scale/token limit");
    std::size_t i=0;if(s[i]=='+')++i;
    std::string digits;int fraction=0;bool point=false,any=false;
    while(i<s.size()&&s[i]!='e'&&s[i]!='E'){
        char c=s[i++];if(c=='.'&&!point){point=true;continue;}
        if(c<'0'||c>'9')throw std::runtime_error("negative/nondecimal PBBS weight");
        any=true;digits+=c;if(point)++fraction;
    }
    if(!any)throw std::runtime_error("missing decimal digits");
    int exponent=0;
    if(i<s.size()){
        ++i;if(i<s.size()&&s[i]=='+')++i;
        exponent=number<int>(s.substr(i));
        if(exponent<-256||exponent>256)throw std::runtime_error("exponent limit");
    }
    auto first=digits.find_first_not_of('0');if(first==std::string::npos)return 0;
    digits.erase(0,first);
    const int shift=exponent+static_cast<int>(scale)-fraction;
    if(shift<0){
        const auto remove=static_cast<std::size_t>(-shift);
        if(remove>=digits.size()||digits.find_first_not_of('0',digits.size()-remove)!=std::string::npos)
            throw std::runtime_error("PBBS weight not exactly representable at requested scale");
        digits.resize(digits.size()-remove);
    }else{
        if(digits.size()+static_cast<std::size_t>(shift)>20)throw std::overflow_error("fixed-point overflow");
        digits.append(static_cast<std::size_t>(shift),'0');
    }
    return number<Cost>(digits);
}
inline ParsedGraph pbbs_weighted(std::istream& in,std::size_t n,unsigned scale,LoadLimits limits={}){
    validate_n(n,limits.vertices);
    if(scale>18)throw std::invalid_argument("PBBS scale limit");
    std::string s,t,w;in>>s;
    if(s!="WeightedEdgeArray")throw std::runtime_error("PBBS header");
    std::vector<Arc> arcs;
    while(in>>s){
        if(!(in>>t>>w))throw std::runtime_error("truncated PBBS edge triple");
        if(arcs.size()>=limits.arcs)throw std::length_error("PBBS arc limit");
        auto u=number<std::size_t>(s),v=number<std::size_t>(t);auto cost=fixed_cost(w,scale);
        if(u>=n||v>=n||cost>(infinity-1)/n)throw std::runtime_error("PBBS arc outside domain");
        arcs.push_back({static_cast<Vertex>(u),static_cast<Vertex>(v),cost});
    }
    no_io_error(in);
    return {CSRGraph(n,arcs,false),arcs.size()};
}

struct GridMap{
    std::size_t width=0,height=0;
    std::vector<bool> open;
    void validate_shape()const{
        if(width==0||height==0||width>no_vertex/height||open.size()!=width*height)
            throw std::invalid_argument("invalid grid shape");
    }
    Vertex id(std::size_t x,std::size_t y)const{
        if(width==0||height==0||width>no_vertex/height||x>=width||y>=height)throw std::out_of_range("grid coordinate");
        return static_cast<Vertex>(y*width+x);
    }
    bool passable(std::size_t x,std::size_t y)const{return open.at(id(x,y));}
};
inline bool getline_cr(std::istream& in,std::string& line){
    if(!std::getline(in,line))return false;
    if(!line.empty()&&line.back()=='\r')line.pop_back();
    return true;
}
inline GridMap movingai_map(std::istream& in,LoadLimits limits={}){
    std::string line;
    auto field=[&](std::string_view label){
        if(!getline_cr(in,line))throw std::runtime_error("truncated grid header");
        auto f=fields(line);
        if(f.size()!=2||f[0]!=label)throw std::runtime_error("invalid grid header");
        return f[1];
    };
    if(field("type")!="octile")throw std::runtime_error("unsupported grid type");
    GridMap g;g.height=number<std::size_t>(field("height"));g.width=number<std::size_t>(field("width"));
    if(g.height==0||g.width==0||g.width>limits.vertices/g.height||g.width>no_vertex/g.height)
        throw std::length_error("grid dimensions");
    if(!getline_cr(in,line)||line!="map")throw std::runtime_error("missing map marker");
    g.open.reserve(g.height*g.width);
    for(std::size_t y=0;y<g.height;++y){
        if(!getline_cr(in,line)||line.size()!=g.width)throw std::runtime_error("wrong grid row length");
        for(char c:line){
            if(c=='.'||c=='G')g.open.push_back(true);
            else if(c=='@'||c=='O'||c=='T')g.open.push_back(false);
            else throw std::runtime_error("unsupported terrain (S/W require explicit model)");
        }
    }
    while(getline_cr(in,line))if(!fields(line).empty())throw std::runtime_error("extra grid rows");
    no_io_error(in);return g;
}
struct GridScenario{
    std::size_t bucket;
    std::string map;
    Vertex source,goal;
    std::string reported_octile_length;
};
namespace detail {
#if defined(__APPLE__) || defined(__linux__)
// The C numeric locale avoids dependence on the caller's locale.
struct ScenarioNumericLocale {
    locale_t value=::newlocale(LC_ALL_MASK,"C",nullptr);
    ScenarioNumericLocale(){
        if(!value)throw std::runtime_error("cannot initialize C numeric locale");
    }
    ~ScenarioNumericLocale(){::freelocale(value);}
    ScenarioNumericLocale(const ScenarioNumericLocale&)=delete;
    ScenarioNumericLocale& operator=(const ScenarioNumericLocale&)=delete;
};

inline bool scenario_length_c_locale(const std::string& token){
    // Match decimal from_chars syntax, not the extended syntax of strtod_l.
    if(token.empty()||token.front()=='+'||
       token.find_first_not_of("0123456789.eE+-")!=std::string::npos)return false;
    static const ScenarioNumericLocale locale;
    char* end=nullptr;
    const int saved_errno=errno;
    errno=0;
    const double length=::strtod_l(token.c_str(),&end,locale.value);
    const int conversion_errno=errno;
    errno=saved_errno;
    if(end==token.c_str()||end!=token.c_str()+token.size()||
       !std::isfinite(length)||length<0)return false;
    if(conversion_errno==ERANGE&&length==std::numeric_limits<double>::max())return false;
    // A nonzero significand rounded to zero is an out-of-range conversion.
    if(length==0){
        const auto exponent=token.find_first_of("eE");
        const auto nonzero=token.find_first_of("123456789");
        if(nonzero!=std::string::npos&&nonzero<exponent)return false;
    }
    return true;
}
#endif

inline bool valid_scenario_length(const std::string& token){
#ifdef __APPLE__
    // Apple libc++ does not provide the floating-point from_chars overload
    // on all supported SDKs. Keep the reference length as text.
    return scenario_length_c_locale(token);
#else
    double length=0;
    const auto r=std::from_chars(token.data(),token.data()+token.size(),length);
    return r.ec==std::errc{}&&r.ptr==token.data()+token.size()&&
           std::isfinite(length)&&length>=0;
#endif
}
}
// Retain the official length as text; it is NOT the oracle for our 4-connected
// unit-cost conversion. Reject scaling and mixed-map scenarios.
inline std::vector<GridScenario> movingai_scenarios(std::istream& in,const GridMap& grid,
                                                      const std::string& expected_map,
                                                      std::size_t limit=1'000'000){
    grid.validate_shape();
    std::string line;
    if(!getline_cr(in,line)||(fields(line)!=std::vector<std::string>{"version","1"}&&
       fields(line)!=std::vector<std::string>{"version","1.0"}))throw std::runtime_error("scenario version");
    std::vector<GridScenario> rows;
    while(getline_cr(in,line)){
        auto f=fields(line);if(f.empty())continue;
        if(f.size()!=9||rows.size()>=limit)throw std::runtime_error("scenario fields/limit");
        const auto slash=f[1].find_last_of("/\\");const auto basename=f[1].substr(slash==std::string::npos?0:slash+1);
        if(basename!=expected_map||number<std::size_t>(f[2])!=grid.width||
           number<std::size_t>(f[3])!=grid.height)throw std::runtime_error("scenario map mismatch");
        const auto sx=number<std::size_t>(f[4]),sy=number<std::size_t>(f[5]),
                   gx=number<std::size_t>(f[6]),gy=number<std::size_t>(f[7]);
        if(!grid.passable(sx,sy)||!grid.passable(gx,gy))throw std::runtime_error("blocked scenario endpoints");
        if(!detail::valid_scenario_length(f[8]))
            throw std::runtime_error("invalid scenario length");
        rows.push_back({number<std::size_t>(f[0]),f[1],grid.id(sx,sy),grid.id(gx,gy),f[8]});
    }
    no_io_error(in);return rows;
}
// Explicit derived problem: 4-neighbor unit weights, all cells retain
// stable IDs; blocked cells isolated. No diagonal/corner cutting.
inline ParsedGraph grid_four_neighbor(const GridMap& grid,LoadLimits limits={}){
    grid.validate_shape();
    validate_n(grid.open.size(),limits.vertices);
    std::vector<Arc> arcs;
    auto push=[&](Vertex u,Vertex v){
        if(arcs.size()>=limits.arcs)throw std::length_error("grid edge limit");
        arcs.push_back({u,v,1});
    };
    for(std::size_t y=0;y<grid.height;++y)for(std::size_t x=0;x<grid.width;++x){
        if(!grid.passable(x,y))continue;
        if(x+1<grid.width&&grid.passable(x+1,y))push(grid.id(x,y),grid.id(x+1,y));
        if(y+1<grid.height&&grid.passable(x,y+1))push(grid.id(x,y),grid.id(x,y+1));
    }
    return {CSRGraph(grid.open.size(),arcs,false),arcs.size()};
}
// No silent normalization when converting to the positive simple dynamic model.
inline DynamicGraph to_dynamic_strict(const CSRGraph& csr){
    DynamicGraph g(csr.size());
    for(std::size_t i=0;i<csr.size();++i)for(auto e:csr.neighbors(static_cast<Vertex>(i))){
        const auto u=static_cast<Vertex>(i);
        if(g.cost(u,e.to))throw std::runtime_error("parallel arcs unsupported in dynamic model");
        g.set_arc(u,e.to,e.weight);
    }
    return g;
}
}
