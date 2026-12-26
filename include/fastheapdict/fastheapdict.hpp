// Author = Hojjat T. Goudarzi
// Public C++20 API candidate. No Boost dependency.
#pragma once
#include <fastheapdict/eager_registry_queue.hpp>
#include <cstdint>
#include <functional>

namespace fastheapdict {
inline constexpr const char* version="2.0.0";

// CP11 default: 8-ary planned repair, linear probing for hash keys.
// Explicit rather than inferring a dense universe or hiding a hash policy.
enum class ProbePolicy { linear, robin_hood };

template<class Key,class Priority,std::size_t Arity=8,
         class Compare=std::less<Priority>,class Hash=std::hash<Key>,
         class Equal=std::equal_to<Key>,class Index=std::uint32_t,
         ProbePolicy Probe=ProbePolicy::linear,bool Instrument=false>
using FastHeapDict=research::FlatEagerQueue<Key,Priority,Arity,Compare,Hash,Equal,Index,
                                           Instrument,Probe==ProbePolicy::robin_hood>;

template<class Key,class Priority,std::size_t Arity=8,
         class Compare=std::less<Priority>,class Index=std::uint32_t,bool Instrument=false>
using DenseFastHeapDict=research::DenseEagerQueue<Key,Priority,Arity,Compare,Index,Instrument>;
// Explicit nonthrowing order for arithmetic priorities and lexicographic
// arithmetic arrays. Arrays containing NaNs need a caller-defined total order.
template<class T> requires std::is_arithmetic_v<T>
struct NothrowArithmeticLessScalar {
    constexpr bool operator()(const T& a,const T& b)const noexcept{return a<b;}
};
template<class T> struct NothrowArithmeticLess;
template<class T> requires std::is_arithmetic_v<T>
struct NothrowArithmeticLess<T> : NothrowArithmeticLessScalar<T> {};
template<class T,std::size_t N> requires std::is_arithmetic_v<T>
struct NothrowArithmeticLess<std::array<T,N>> {
    constexpr bool operator()(const std::array<T,N>& a,const std::array<T,N>& b)const noexcept{
        for(std::size_t i=0;i<N;++i){if(a[i]<b[i])return true;if(b[i]<a[i])return false;}
        return false;
    }
};

// CP10 opt-in candidate: narrow padding, deferred key ownership, and direct
// repair only if Compare is statically nonthrowing. Throwing comparators retain
// the transactional two-phase route. The default public aliases above use the frozen CP11 design.
template<class Key,class Priority,std::size_t Arity=4,
         class Compare=std::less<Priority>,class Hash=std::hash<Key>,
         class Equal=std::equal_to<Key>,class Index=std::uint32_t,
         ProbePolicy Probe=ProbePolicy::linear,bool Instrument=false>
using OptimizedFastHeapDict=research::FlatEagerQueue<Key,Priority,Arity,Compare,Hash,Equal,Index,
    Instrument,Probe==ProbePolicy::robin_hood,true,
    std::is_nothrow_invocable_r_v<bool,const Compare&,const Priority&,const Priority&>,true>;

template<class Key,class Priority,std::size_t Arity=4,
         class Compare=std::less<Priority>,class Index=std::uint32_t,bool Instrument=false>
using OptimizedDenseFastHeapDict=research::DenseEagerQueue<Key,Priority,Arity,Compare,Index,Instrument,
    std::is_nothrow_invocable_r_v<bool,const Compare&,const Priority&,const Priority&>>;
}
