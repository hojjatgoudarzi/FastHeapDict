// Author = Hojjat T. Goudarzi
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <fastheapdict/eager_registry_queue.hpp>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <map>
#include <random>
#include <string>
#include <limits>
#include <memory>
#include <vector>
using namespace fastheapdict::research;

struct Hash {
    static inline std::uint64_t calls=0;
    static inline bool fail=false;
    std::size_t operator()(unsigned k) const {
        ++calls;if(fail)throw std::runtime_error("hash failure");return std::hash<unsigned>{}(k);
    }
};
struct Equal {
    static inline std::uint64_t calls=0;
    static inline bool fail=false;
    bool operator()(unsigned a,unsigned b)const{
        ++calls;if(fail)throw std::runtime_error("equal failure");return a==b;
    }
};
struct WrapHash {
    static inline std::uint64_t calls=0;
    std::size_t operator()(unsigned)const noexcept{
        ++calls;return std::numeric_limits<std::size_t>::max()-2;
    }
};
struct Less {
    static inline bool fail=false;
    bool operator()(int a,int b)const{
        if(fail)throw std::runtime_error("compare failure");
        return a<b;
    }
};

template<class Q,class Map>
void verify(Q& q,const Map& ref){
    assert(q.check_invariants()&&q.size()==ref.size()&&q.resident_size()==ref.size());
    if(!ref.empty()){
        auto top=q.top();assert(ref.at(top.key)==top.priority);
        assert(top.priority==std::min_element(ref.begin(),ref.end(),
                 [](const auto& a,const auto& b){return a.second<b.second;})->second);
    }
    for(const auto& [k,p]:ref){assert(q.contains(k));assert(q.priority(k)==p);}
}

template<class Q,class Counter>
void randomized(Q& q,Counter& h,std::uint64_t allowed,unsigned seed){
    std::mt19937 rng(seed);
    std::map<unsigned,int> ref;
    for(int t=0;t<6000;++t){
        auto k=static_cast<unsigned>(rng()%96);
        int p=static_cast<int>(rng()%101)-50;
        const bool present=ref.contains(k);
        const auto before=h;
        bool hashed=true;
        switch(rng()%10){
          case 0:
            assert(q.insert(k,p)==!present);
            if(!present)ref[k]=p;
            break;
          case 1:assert(q.insert_or_assign(k,p)==!present);ref[k]=p;break;
          case 2:
            if(present){q.update(k,p);ref[k]=p;}
            else{try{q.update(k,p);assert(false);}catch(const std::out_of_range&){}}
            break;
          case 3:assert(q.erase(k)==present);if(present)ref.erase(k);break;
          case 4:
            hashed=false;
            if(!ref.empty()){auto [key,v]=q.pop();assert(ref.at(key)==v);
                assert(v==std::min_element(ref.begin(),ref.end(),
                       [](const auto&a,const auto&b){return a.second<b.second;})->second);
                ref.erase(key);}
            else{try{q.pop();assert(false);}catch(const std::out_of_range&){}}
            break;
          case 5:assert(q.contains(k)==present);break;
          case 6:
            if(present){q.decrease_key(k,ref[k]-1);--ref[k];}
            else hashed=false;
            break;
          case 7:
            if(present){q.increase_key(k,ref[k]+1);++ref[k];}
            else hashed=false;
            break;
          case 8:
            hashed=false;
            if(rng()%32==0){q.clear();ref.clear();}
            else if(rng()%8==0)q.reserve(96);
            break;
          case 9:
            if(present){assert(q.priority(k)==ref.at(k));}
            else{try{q.priority(k);assert(false);}catch(const std::out_of_range&){}}
            break;
        }
        assert(h-before==(hashed?allowed:0));
        verify(q,ref);
    }
}
template<std::size_t D> void random_family(){
    for(unsigned s=0;s<6;++s){
        FlatEagerQueue<unsigned,int,D,std::less<int>,Hash,Equal,std::uint32_t,true> flat;
        randomized(flat,Hash::calls,1,1000+s);
        FlatEagerQueue<unsigned,int,D,std::less<int>,WrapHash,std::equal_to<unsigned>,std::uint32_t,true> collision;
        randomized(collision,WrapHash::calls,1,1000+s);
        FlatEagerQueue<unsigned,int,D,std::less<int>,Hash,Equal,std::uint32_t,true,true> robin;
        randomized(robin,Hash::calls,1,1000+s);
        FlatEagerQueue<unsigned,int,D,std::less<int>,WrapHash,std::equal_to<unsigned>,std::uint32_t,true,true> robin_collision;
        randomized(robin_collision,WrapHash::calls,1,1000+s);
        DenseEagerQueue<unsigned,int,D,std::less<int>,std::uint32_t,true> dense(96);
        randomized(dense,Hash::calls,0,1000+s);
    }
}

template<bool RH> void wrap_cluster(){
    FlatEagerQueue<unsigned,int,4,std::less<int>,WrapHash,std::equal_to<unsigned>,std::uint8_t,true,RH> q;
    for(unsigned k=0;k<255;++k)assert(q.insert(k,static_cast<int>(k)));
    try{q.insert(300,0);assert(false);}catch(const std::length_error&){}
    assert(q.size()==255&&q.check_invariants());
    auto before=WrapHash::calls;
    for(unsigned i=0;i<255;++i){
        auto [key,p]=q.pop();assert(key==i&&p==static_cast<int>(i));assert(q.check_invariants());
        assert(WrapHash::calls==before);
    }
    assert(q.resident_size()==0);
    assert(q.counts().bucket_shifts>0&&q.counts().compact_relocations>0);
    assert(q.insert(300,1));assert(q.pop().first==300);
    DenseEagerQueue<unsigned,int,4,std::less<int>,std::uint8_t,true> d(255);
    for(unsigned k=0;k<255;++k)assert(d.insert(k,static_cast<int>(255-k)));
    for(unsigned k=255;k>0;--k)assert(d.pop().first==k-1);
    try{d.contains(255);assert(false);}catch(const std::out_of_range&){}
    try{DenseEagerQueue<unsigned,int,4,std::less<int>,std::uint8_t> bad(256);assert(false);}
    catch(const std::length_error&){}
    std::cout<<"PASS wraparound constant-hash 255-record cluster, narrow IDs, dense range check\n";
}

// The exact probe count requires adjacent home buckets on every standard library.
struct IdentityHash {
    static inline std::uint64_t calls=0;
    std::size_t operator()(unsigned k) const noexcept {
        ++calls;return static_cast<std::size_t>(k);
    }
};

template<bool RH>
std::uint64_t deletion_barrier(){
    FlatEagerQueue<unsigned,int,4,std::less<int>,IdentityHash,Equal,std::uint32_t,true,RH> q;
    q.reserve(128);
    assert(q.bucket_count()==256);
    for(unsigned k=0;k<128;++k)q.insert(k,static_cast<int>(k));
    const auto before=q.counts();
    const auto hashes=IdentityHash::calls;
    for(unsigned t=0;t<128;++t){
        assert(q.pop().first==0);
        assert(q.insert(0,0));
        assert(q.check_invariants());
    }
    const auto after=q.counts();
    assert(IdentityHash::calls-hashes==128);
    assert(after.bucket_shifts==before.bucket_shifts);
    const auto probes=after.deletion_probes-before.deletion_probes;
    assert(probes==(RH?128:128*128));
    return probes;
}
template<bool RH>
using ThrowQueue=FlatEagerQueue<unsigned,int,4,Less,Hash,Equal,std::uint32_t,true,RH>;
template<bool RH> void throwing_callbacks(){
    ThrowQueue<RH> q;std::map<unsigned,int> ref;
    for(unsigned k=0;k<20;++k){q.insert(k,static_cast<int>(k));ref[k]=static_cast<int>(k);}
    Hash::fail=true;
    try{q.insert(100,3);assert(false);}catch(const std::runtime_error&){}
    // pop must work even if Hash and Equal reject all invocations.
    Equal::fail=true;
    const auto hc=Hash::calls,ec=Equal::calls;
    for(int i=0;i<4;++i){auto [k,p]=q.pop();assert(p==i);ref.erase(k);}
    assert(hc==Hash::calls&&ec==Equal::calls);
    Hash::fail=false;
    try{q.contains(5);assert(false);}catch(const std::runtime_error&){}
    Equal::fail=false;verify(q,ref);
    Less::fail=true;
    try{q.insert(99,-100);assert(false);}catch(const std::runtime_error&){}
    try{q.update(12,-100);assert(false);}catch(const std::runtime_error&){}
    try{q.pop();assert(false);}catch(const std::runtime_error&){}
    Less::fail=false;verify(q,ref);
    std::cout<<"PASS throwing Hash/Equal/Compare; known-ID pop needs neither Hash nor Equal\n";
}

struct Resource final:std::pmr::memory_resource {
    std::size_t live=0,peak=0,allocs=0,deallocs=0;
    int until_fail=-1;
    void* do_allocate(std::size_t bytes,std::size_t alignment)override{
        if(until_fail==0)throw std::bad_alloc();
        if(until_fail>0)--until_fail;
        auto p=std::pmr::new_delete_resource()->allocate(bytes,alignment);
        live+=bytes;peak=std::max(peak,live);++allocs;return p;
    }
    void do_deallocate(void* p,std::size_t bytes,std::size_t alignment)override{
        assert(live>=bytes);live-=bytes;++deallocs;
        std::pmr::new_delete_resource()->deallocate(p,bytes,alignment);
    }
    bool do_is_equal(const std::pmr::memory_resource& other)const noexcept override{return this==&other;}
};
template<bool RH> void allocation_failures(){
    int failures=0, successes=0;
    for(unsigned n:{0u,1u,2u,8u,16u}){
        for(int fail=0;fail<4;++fail){
            Resource r;
            {
                ThrowQueue<RH> q(Less{},Hash{},Equal{},&r);
                std::map<unsigned,int> ref;
                for(unsigned k=0;k<n;++k){q.insert(k,static_cast<int>(k));ref[k]=static_cast<int>(k);}
                r.until_fail=fail;
                try{assert(q.insert(n,-1));ref[n]=-1;++successes;}
                catch(const std::bad_alloc&){++failures;}
                r.until_fail=-1;
                verify(q,ref);assert(r.live==q.vector_bytes());
                q.clear();assert(q.empty()&&q.check_invariants()&&r.live==q.vector_bytes());
                assert(q.insert(99,1));assert(q.pop().first==99);
            }
            assert(r.live==0&&r.allocs==r.deallocs);
        }
    }
    assert(failures==15&&successes==5);
    for(int f=0;f<2;++f){
        Resource r;
        {DenseEagerQueue<unsigned,int> q(32,{},&r);
         r.until_fail=f;
         try{q.insert(2,4);assert(f==1);}catch(const std::bad_alloc&){assert(f==0);}
         r.until_fail=-1;assert(q.check_invariants()&&q.size()==static_cast<std::size_t>(f));
         assert(q.vector_bytes()==r.live);}
        assert(r.live==0);
    }
    std::cout<<"PASS 15 injected allocation failures across flat growth, 5 successful controls; dense failure and accounting\n";
}

struct Owned {
    static inline bool throw_copy=false;
    unsigned id;
    std::shared_ptr<unsigned> lifetime;
    explicit Owned(unsigned v):id(v),lifetime(std::make_shared<unsigned>(v)){}
    Owned(const Owned& x):id(x.id),lifetime(x.lifetime){
        if(throw_copy)throw std::runtime_error("copy failure");
    }
    Owned(Owned&&) noexcept=default;
    Owned& operator=(Owned&&) noexcept=default;
    bool operator==(const Owned& other)const noexcept{return id==other.id;}
};
struct OwnedHash{std::size_t operator()(const Owned& x)const noexcept{return x.id;}};
void generic_keys(){
    FlatEagerQueue<Owned,int,4,std::less<int>,OwnedHash> q;
    Owned a(1),b(2),c(3);
    std::weak_ptr<unsigned> weak=a.lifetime;
    q.insert(std::move(a),1);q.insert(std::move(b),2);q.insert(std::move(c),3);
    Owned::throw_copy=true;
    try{q.pop();assert(false);}catch(const std::runtime_error&){}
    Owned::throw_copy=false;
    assert(q.size()==3&&q.check_invariants()&&q.counts().cold_registrations==0);
    {auto popped=q.pop();assert(popped.first.id==1&&!weak.expired());}
    assert(weak.expired()&&q.check_invariants());
    FlatEagerQueue<std::string,double> strings;
    strings.insert("one",1.0);strings.insert("two",2.0);
    try{strings.insert("n",std::numeric_limits<double>::quiet_NaN());assert(false);}
    catch(const std::invalid_argument&){}
    strings.update("two",-std::numeric_limits<double>::infinity());
    assert(strings.pop().first=="two"&&strings.pop().first=="one");
    std::cout<<"PASS generic owned/string keys, copy exception, eager lifetime, NaN/infinity\n";
}

template<class Q> void api_contract(Q& q){
    assert(q.insert(2,8));assert(!q.insert(2,4));assert(q.priority(2)==8);
    assert(!q.insert_or_assign(2,4));assert(q.priority(2)==4);
    assert(q.insert_or_assign(3,5));
    for(int p:{4,5}){try{q.decrease_key(2,p);assert(false);}catch(const std::invalid_argument&){}}
    for(int p:{4,3}){try{q.increase_key(2,p);assert(false);}catch(const std::invalid_argument&){}}
    assert(q.priority(2)==4);
    q.increase_key(2,6);assert(q.top().key==3);
    q.decrease_key(2,2);assert(q.top().key==2);
    assert(!q.erase(5));assert(q.erase(2));assert(!q.contains(2));
    assert(q.pop().first==3&&q.empty());
    try{q.top();assert(false);}catch(const std::out_of_range&){}
    try{q.pop();assert(false);}catch(const std::out_of_range&){}
}
int main(){
    random_family<2>();random_family<4>();random_family<8>();
    std::cout<<"PASS 540000 randomized operations: 3 arities x 5 registry/hash cases x 6 seeds x 6000\n";
    wrap_cluster<false>();wrap_cluster<true>();
    auto linear=deletion_barrier<false>(),robin=deletion_barrier<true>();
    std::cout<<"PASS home-bucket scan counterexample: "<<linear<<" linear vs "<<robin<<" Robin Hood deletion probes (128 repetitions)\n";
    throwing_callbacks<false>();throwing_callbacks<true>();
    allocation_failures<false>();allocation_failures<true>();generic_keys();
    FlatEagerQueue<unsigned,int> flat;DenseEagerQueue<unsigned,int> dense(8);
    api_contract(flat);api_contract(dense);
    std::cout<<"PASS strict insert/update/erase/pop API on uninstrumented paths\n";
    std::cout<<"ALL EAGER REGISTRY TESTS PASSED\n";
}
