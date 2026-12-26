// Author = Hojjat T. Goudarzi
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <fastheapdict/fastheapdict.hpp>
#include <cassert>
#include <iostream>
#include <map>
#include <memory_resource>
#include <random>
#include <string>

using namespace fastheapdict;
static_assert(std::is_same_v<FastHeapDict<unsigned,int>,FastHeapDict<unsigned,int,8>>);
static_assert(std::is_same_v<DenseFastHeapDict<unsigned,int>,DenseFastHeapDict<unsigned,int,8>>);
static_assert(std::is_same_v<FastHeapDict<unsigned,int>,research::FlatEagerQueue<unsigned,int,8>>);
static_assert(std::is_same_v<DenseFastHeapDict<unsigned,int>,research::DenseEagerQueue<unsigned,int,8>>);

struct Resource final:std::pmr::memory_resource{
    std::size_t live=0,peak=0;
    int fail=-1;
    void* do_allocate(std::size_t n,std::size_t a)override{
        if(fail==0)throw std::bad_alloc();
        if(fail>0)--fail;
        auto p=std::pmr::new_delete_resource()->allocate(n,a);
        live+=n;peak=std::max(live,peak);return p;
    }
    void do_deallocate(void* p,std::size_t n,std::size_t a)override{
        assert(live>=n);live-=n;std::pmr::new_delete_resource()->deallocate(p,n,a);
    }
    bool do_is_equal(const std::pmr::memory_resource& other)const noexcept override{return this==&other;}
};
struct Hash{
    static inline bool disabled=false;
    static inline unsigned calls=0;
    std::size_t operator()(unsigned k)const{
        ++calls;if(disabled)throw std::runtime_error("hash forbidden");return k;
    }
};
struct Equal{
    static inline bool disabled=false;
    bool operator()(unsigned a,unsigned b)const{
        if(disabled)throw std::runtime_error("equal forbidden");
        return a==b;
    }
};
template<ProbePolicy Probe> using Queue=FastHeapDict<unsigned,int,4,std::less<int>,Hash,Equal,
                                                          std::uint32_t,Probe,true>;
template<class Q>
void verify(const Q& q,const std::map<unsigned,int>& m){
    assert(q.check_invariants()&&q.size()==m.size());
    if(m.empty())assert(!q.try_peek());
    else{
        auto [k,p]=q.peek();
        assert(m.at(k)==p);
        assert(q.try_peek()==q.peek());
        for(auto [key,value]:m)assert(p<=value&&q.try_priority(key)==value);
    }
    assert(!q.try_priority(1000000));
}
template<ProbePolicy Probe> void memory(){
    Resource r;
    {
        Queue<Probe> q({},Hash{},Equal{},&r);
        q.reserve(1024);
        std::map<unsigned,int> m;
        for(unsigned k=0;k<1024;++k){q.insert(k,k);m[k]=k;}
        for(unsigned k=0;k<1016;++k){assert(q.pop().first==k);m.erase(k);}
        const auto before=q.vector_bytes();assert(before==r.live);
        const auto hash=Hash::calls;Hash::disabled=Equal::disabled=true;
        q.shrink_to_fit();
        Hash::disabled=Equal::disabled=false;
        assert(Hash::calls==hash&&q.vector_bytes()==r.live&&q.vector_bytes()<before/16);
        verify(q,m);
        const auto after=q.vector_bytes();
        std::cout<<"PASS flat explicit release bytes "<<before<<" -> "<<after<<" (8 of 1024 keys)\n";
        q.reserve(512);
        assert(q.trim_if_sparse());
        assert(!q.trim_if_sparse());
        verify(q,m);
        // Exercise population changes + explicit hysteretic checks.
        std::mt19937 rng(900);
        for(unsigned i=0;i<18000;++i){
            const auto k=static_cast<unsigned>(rng()%200);
            if(rng()%2){q.insert_or_assign(k,static_cast<int>(k));m[k]=static_cast<int>(k);}
            else {assert(q.erase(k)==(m.erase(k)>0));}
            if(i%17==0)q.trim_if_sparse();
            if(i%211==0)q.shrink_to_fit();
            assert(q.vector_bytes()==r.live);
            if(i%19==0)verify(q,m);
        }
        verify(q,m);
        q.clear_and_release();assert(q.empty()&&q.vector_bytes()==0&&r.live==0);
        assert(!q.try_pop()&&!q.try_peek());assert(q.insert(10,1));assert(q.try_pop()->first==10);
    }
    assert(r.live==0);
}
template<ProbePolicy Probe> void failures(){
    // All three staging allocations (heap, record, table) must fail safely.
    Resource r;
    {
        Queue<Probe> q({},Hash{},Equal{},&r);
        q.reserve(128);std::map<unsigned,int> m;
        for(unsigned k=0;k<15;++k){q.insert(k,k);m[k]=k;}
        const auto bytes=q.vector_bytes();
        for(int fail=0;fail<3;++fail){
            r.fail=fail;
            try{q.shrink_to_fit();assert(false);}catch(const std::bad_alloc&){}
            r.fail=-1;assert(q.vector_bytes()==bytes&&r.live==bytes);verify(q,m);
        }
        q.shrink_to_fit();assert(q.vector_bytes()<bytes);verify(q,m);
    }
    assert(r.live==0);
}
void dense(){
    Resource r;
    {
        DenseFastHeapDict<unsigned,int> q(1024,{},&r);
        const auto domain_bytes=q.vector_bytes();
        q.reserve(1024);
        for(unsigned k=0;k<64;++k)q.insert(k,k);
        for(unsigned k=0;k<60;++k)assert(q.pop().first==k);
        const auto before=q.vector_bytes();
        q.shrink_to_fit();assert(q.vector_bytes()<before&&q.registry_slots()==1024);
        for(unsigned k=60;k<64;++k)assert(q.priority(k)==static_cast<int>(k));
        q.clear_and_release();assert(q.vector_bytes()==domain_bytes&&q.registry_slots()==1024);
        assert(q.insert(1023,0)&&q.pop().first==1023);
        try{q.contains(1024);assert(false);}catch(const std::out_of_range&){}
        std::cout<<"PASS dense releases heap allocation, preserves domain and rejects outside keys\n";
    }
    assert(r.live==0);
}
void const_public(){
    FastHeapDict<std::string,double> q;
    q.insert("x",2.0);
    const auto& v=q;assert(v.contains("x")&&v.priority("x")==2.0&&v.try_priority("x")==2.0);
    assert(!v.try_priority("y")&&v.peek().first=="x");
    auto copy=v.peek();q.clear_and_release();assert(copy.first=="x");
}
int main(){
    memory<ProbePolicy::linear>();memory<ProbePolicy::robin_hood>();
    failures<ProbePolicy::linear>();failures<ProbePolicy::robin_hood>();dense();const_public();
    std::cout<<"PASS 36000 mixed trim/update operations and six staged allocation failures\n";
    std::cout<<"ALL PUBLIC API / MEMORY TESTS PASSED\n";
}
