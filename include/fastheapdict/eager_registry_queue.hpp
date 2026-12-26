// Author = Hojjat T. Goudarzi
// FastHeapDict V2 independent research candidate, eager registry paths.
#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory_resource>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace fastheapdict::research {

struct RegistryCounts {
    std::uint64_t lookup_probes=0, placement_probes=0, deletion_probes=0;
    std::uint64_t equality_calls=0, bucket_shifts=0, insertion_bucket_swaps=0, rehashes=0;
    std::uint64_t compact_relocations=0, heap_id_patches=0;
    std::uint64_t shifted_entries=0, cold_registrations=0;
};

template<class Index>
struct RegistryTraits {
    static_assert(std::is_integral_v<Index> && std::is_unsigned_v<Index> &&
                  !std::is_same_v<Index,bool> && sizeof(Index)<=sizeof(std::size_t));
    static constexpr Index nil=std::numeric_limits<Index>::max();
    static constexpr std::size_t limit=static_cast<std::size_t>(nil);
    struct Relocation { Index from=nil, to=nil, position=nil; };
    struct Lookup { Index id=nil; std::size_t hash=0, bucket=0; bool vacant=false; };
    template<class T>
    static void reserve_geometric(std::pmr::vector<T>& v,std::size_t needed) {
        const auto max=std::min(limit,v.max_size());
        if (needed>max) throw std::length_error("FastHeapDict: index capacity exceeded");
        if (needed<=v.capacity()) return;
        const auto cap=v.capacity();
        const auto grown=cap>max/2?max:std::max<std::size_t>(1,cap*2);
        v.reserve(std::max(needed,grown));
    }
};

// Dense compact records plus a linear-probing table of integer record IDs.
// A full hash and reverse bucket are stored in each record. Deleting an ID
// needs neither the user's Hash nor Equal. No tombstones are accumulated.
template<class Key,class Index,class Hash,class Equal,bool Instrument,bool RobinHood=false,bool Packed=false>
class FlatRegistry {
    using Traits=RegistryTraits<Index>;
public:
    using key_type=Key;
    using index_type=Index;
    using Lookup=typename Traits::Lookup;
    using Relocation=typename Traits::Relocation;
    static constexpr auto nil=Traits::nil;
    static constexpr auto limit=Traits::limit;
private:
    static_assert(std::is_copy_constructible_v<Key> &&
                  std::is_nothrow_move_constructible_v<Key> &&
                  std::is_nothrow_move_assignable_v<Key> &&
                  std::is_nothrow_destructible_v<Key>);
    // Reorder fields, without bit truncation or packed/unaligned loads.
    // On a typical LP64 ABI (uint32 keys/IDs), 32 -> 24 bytes per record.
    struct OriginalRecord { Key key; std::size_t hash,bucket; Index position; };
    struct PackedRecord { std::size_t hash,bucket; Key key; Index position; };
    static constexpr bool use_packed=Packed && sizeof(PackedRecord)<=sizeof(OriginalRecord);
    using Record=std::conditional_t<use_packed,PackedRecord,OriginalRecord>;
    static Record make_record(Key&& key,std::size_t hash,std::size_t bucket,Index position) noexcept {
        if constexpr(use_packed)return {hash,bucket,std::move(key),position};
        else return {std::move(key),hash,bucket,position};
    }
    std::pmr::vector<Record> records_;
    std::pmr::vector<Index> table_;
    [[no_unique_address]] Hash hash_;
    [[no_unique_address]] Equal equal_;
    mutable RegistryCounts counts_;
    void tick(std::uint64_t RegistryCounts::* member) const noexcept {
        if constexpr(Instrument) ++(counts_.*member);
    }
    std::size_t mask() const noexcept {return table_.size()-1;}
    static std::size_t circular_distance(std::size_t from,std::size_t to,
                                         std::size_t mask) noexcept {
        return (to-from)&mask;
    }
    std::size_t table_needed(std::size_t n) const {
        if (n>limit) throw std::length_error("FastHeapDict: registry limit");
        if (!n) return 0;
        // power of two, max load 1/2; bound checked before doubling
        std::size_t m=2;
        while(m/2<n) {
            if(m>table_.max_size()/2) throw std::length_error("FastHeapDict: table limit");
            m*=2;
        }
        if(m>table_.max_size())throw std::length_error("FastHeapDict: table limit");
        return m;
    }
    // Place an already-owned record using its cached hash. In Robin Hood
    // mode swap bucket IDs (not keys) when the incoming displacement wins.
    void place(Index id,std::size_t i,std::pmr::vector<Index>& table) noexcept {
        const auto m=table.size()-1;
        for(;;i=(i+1)&m) {
            tick(&RegistryCounts::placement_probes);
            const auto occupant=table[i];
            if(occupant==nil){
                table[i]=id;records_[id].bucket=i;return;
            }
            if constexpr(RobinHood) {
                if(circular_distance(records_[occupant].hash&m,i,m)<
                   circular_distance(records_[id].hash&m,i,m)){
                    table[i]=id;records_[id].bucket=i;id=occupant;
                    tick(&RegistryCounts::insertion_bucket_swaps);
                }
            }
        }
    }
    void grow_table(std::size_t n) {
        const auto m=table_needed(n);
        if(m<=table_.size())return;
        std::pmr::vector<Index> next(m,nil,table_.get_allocator());
        // From this point only nonthrowing work; all stored hash values reused.
        for(std::size_t id=0;id<records_.size();++id) {
            place(static_cast<Index>(id),records_[id].hash&(m-1),next);
        }
        table_.swap(next);
        tick(&RegistryCounts::rehashes);
    }
public:
    explicit FlatRegistry(Hash hash={},Equal equal={},
                          std::pmr::memory_resource* resource=std::pmr::get_default_resource())
        :records_(resource),table_(resource),hash_(std::move(hash)),equal_(std::move(equal)) {}
    std::size_t size() const noexcept {return records_.size();}
    std::size_t slots() const noexcept {return records_.size();}
    std::size_t record_capacity() const noexcept{return records_.capacity();}
    std::size_t bucket_count() const noexcept{return table_.size();}
    static constexpr std::size_t record_bytes() noexcept{return sizeof(Record);}
    std::size_t vector_bytes() const noexcept {
        return records_.capacity()*sizeof(Record)+table_.capacity()*sizeof(Index);
    }
    RegistryCounts counts() const noexcept{return counts_;}
    Lookup lookup(const Key& k) const {
        // One user hash even on an empty table, so insertion never rehashes k.
        const std::size_t h=hash_(k);
        if(table_.empty())return {nil,h,0,true};
        for(auto i=h&mask();;i=(i+1)&mask()){
            tick(&RegistryCounts::lookup_probes);
            const auto id=table_[i];
            if(id==nil)return {nil,h,i,true};
            const auto& r=records_[id];
            if constexpr(RobinHood){
                if(circular_distance(r.hash&mask(),i,mask())<
                   circular_distance(h&mask(),i,mask()))return {nil,h,i};
            }
            if(r.hash==h){
                tick(&RegistryCounts::equality_calls);
                if(equal_(r.key,k))return {id,h,i};
            }
        }
    }
    const Key& key(Index id) const noexcept {return records_[id].key;}
    Index position(Index id) const noexcept{return records_[id].position;}
    void set_position(Index id,Index p) noexcept{records_[id].position=p;}
    void reserve(std::size_t n) {
        Traits::reserve_geometric(records_,n);
        grow_table(n);
    }
    // Lookup must precede allocation; its empty/early-stop bucket remains valid until growth.
    Index insert_new(Key&& key,Lookup found,Index p) {
        assert(found.id==nil);
        const auto old_size=table_.size();
        reserve(size()+1);
        const bool unchanged=old_size==table_.size();
        const auto b=unchanged?found.bucket:(found.hash&mask());
        auto id=static_cast<Index>(size());
        records_.push_back(make_record(std::move(key),found.hash,b,p));
        if(unchanged&&found.vacant){
            assert(table_[b]==nil);table_[b]=id;
        }else place(id,b,table_);
        tick(&RegistryCounts::cold_registrations);
        return id;
    }
    Relocation erase_known(Index victim) noexcept {
        auto hole=records_[victim].bucket;
        const auto m=mask();
        // Scan until first empty bucket. Move an entry only if its search
        // interval crosses the hole, including wraparound at bucket zero.
        for(auto j=(hole+1)&m;;j=(j+1)&m) {
            tick(&RegistryCounts::deletion_probes);
            auto id=table_[j];
            if(id==nil)break;
            auto& r=records_[id];
            auto home=r.hash&m;
            if constexpr(RobinHood){
                if(home==j)break; // no subsequent search can cross this barrier
            }
            if(circular_distance(home,hole,m)<circular_distance(home,j,m)){
                table_[hole]=id;
                r.bucket=hole;
                hole=j;
                tick(&RegistryCounts::bucket_shifts);
            }
        }
        table_[hole]=nil;
        const auto last=static_cast<Index>(size()-1);
        if(victim==last){records_.pop_back();return {};}
        records_[victim]=std::move(records_[last]);
        auto& r=records_[victim];
        table_[r.bucket]=victim;
        records_.pop_back();
        tick(&RegistryCounts::compact_relocations);
        return {last,victim,r.position};
    }
    void clear() noexcept {
        records_.clear();
        std::fill(table_.begin(),table_.end(),nil);
    }
    bool sparse_for_trim() const noexcept {
        return (records_.capacity()>=64 && size()<=records_.capacity()/4) ||
               (table_.size()>=128 && size()<=table_.size()/8);
    }
    // All allocating work precedes the first move/registry mutation.
    // Preserve compact IDs, inverse positions and key hashes.
    void trim_capacity(std::size_t target) {
        assert(target>=size());
        const bool trim_records=target<records_.capacity();
        const auto wanted=target<=table_.size()/2?table_needed(target):table_.size();
        const bool trim_table=wanted<table_.size();
        if(!trim_records&&!trim_table)return;
        std::pmr::vector<Record> next_records(records_.get_allocator());
        std::pmr::vector<Index> next_table(table_.get_allocator());
        if(trim_records)next_records.reserve(target);
        if(trim_table)next_table.resize(wanted,nil);
        if(trim_records){
            for(auto& r:records_)next_records.push_back(std::move(r));
            records_.swap(next_records);
        }
        if(trim_table){
            for(std::size_t id=0;id<size();++id)
                place(static_cast<Index>(id),records_[id].hash&(wanted-1),next_table);
            table_.swap(next_table);
            tick(&RegistryCounts::rehashes);
        }
    }
    // Structural check only: does not call user Hash/Equal or alter counters.
    bool check_invariants() const {
        if(table_.empty())return records_.empty();
        if((table_.size()&(table_.size()-1)) || size()>table_.size()/2)return false;
        std::size_t occupied=0;
        for(std::size_t b=0;b<table_.size();++b){
            auto id=table_[b];
            if(id==nil)continue;
            if(id>=size()||records_[id].bucket!=b)return false;
            ++occupied;
        }
        if(occupied!=size())return false;
        for(std::size_t id=0;id<size();++id){
            const auto& r=records_[id];
            if(r.bucket>=table_.size()||table_[r.bucket]!=id)return false;
            for(auto i=r.hash&mask();i!=r.bucket;i=(i+1)&mask()){
                if(table_[i]==nil)return false;
                if constexpr(RobinHood){
                    if(circular_distance(records_[table_[i]].hash&mask(),i,mask())<
                       circular_distance(r.hash&mask(),i,mask()))return false;
                }
            }
        }
        return true;
    }
};

// Explicitly bounded integer domain [0,U), identity IDs, no hash interface.
// No duplicate stored key in the index; only U inverse positions.
template<class Key,class Index,bool Instrument>
class DenseRegistry {
    using Traits=RegistryTraits<Index>;
public:
    using key_type=Key;
    using index_type=Index;
    using Lookup=typename Traits::Lookup;
    using Relocation=typename Traits::Relocation;
    static constexpr auto nil=Traits::nil;
    static constexpr auto limit=Traits::limit;
private:
    static_assert(std::is_integral_v<Key> && std::is_unsigned_v<Key> &&
                  !std::is_same_v<Key,bool> && sizeof(Key)<=sizeof(std::size_t));
    std::pmr::vector<Index> pos_;
    std::size_t size_=0;
    RegistryCounts counts_;
public:
    explicit DenseRegistry(std::size_t universe,
                           std::pmr::memory_resource* resource=std::pmr::get_default_resource())
        :pos_(resource) {
        if(universe>limit || (universe && universe-1>std::numeric_limits<Key>::max()))
            throw std::length_error("FastHeapDict: invalid dense universe");
        pos_.resize(universe,nil);
    }
    std::size_t size() const noexcept{return size_;}
    std::size_t slots() const noexcept{return pos_.size();}
    std::size_t record_capacity() const noexcept{return pos_.capacity();}
    std::size_t bucket_count() const noexcept{return 0;}
    std::size_t vector_bytes() const noexcept{return pos_.capacity()*sizeof(Index);}
    RegistryCounts counts() const noexcept{return counts_;}
    Lookup lookup(Key key) const {
        const auto k=static_cast<std::size_t>(key);
        if(k>=pos_.size())throw std::out_of_range("FastHeapDict: key outside dense domain");
        return {pos_[k]==nil ? nil:static_cast<Index>(k),0,k};
    }
    Key key(Index id) const noexcept{return static_cast<Key>(id);}
    Index position(Index id) const noexcept{return pos_[id];}
    void set_position(Index id,Index p) noexcept{pos_[id]=p;}
    void reserve(std::size_t n) const {
        if(n>pos_.size())throw std::length_error("FastHeapDict: dense universe limit");
    }
    Index insert_new(Key&&,Lookup found,Index p) noexcept {
        assert(found.id==nil && found.bucket<pos_.size() && pos_[found.bucket]==nil);
        pos_[found.bucket]=p;++size_;
        if constexpr(Instrument) ++counts_.cold_registrations;
        return static_cast<Index>(found.bucket);
    }
    Relocation erase_known(Index id) noexcept {
        pos_[id]=nil;--size_;return {};
    }
    void clear() noexcept{std::fill(pos_.begin(),pos_.end(),nil);size_=0;}
    bool sparse_for_trim()const noexcept{return false;} // domain remains fixed
    void trim_capacity(std::size_t)noexcept{}
    bool check_invariants() const {
        return static_cast<std::size_t>(std::count_if(pos_.begin(),pos_.end(),
                 [](Index p){return p!=nil;}))==size_;
    }
};

// One shared heap-repair implementation. Registry key references are private
// except top/view; any nonconst operation (even a failed allocation) may
// invalidate views. No external handles or iterator-stability promises.
template<class Registry,class Priority,std::size_t Arity,class Compare,bool Instrument,
         bool Direct=false,bool Deferred=false>
class EagerRegistryQueue {
    using Key=typename Registry::key_type;
    using Index=typename Registry::index_type;
    using Traits=RegistryTraits<Index>;
    static constexpr auto nil=Traits::nil;
    static constexpr auto limit=Traits::limit;
    static_assert(Arity>=2);
    static_assert(!Direct || std::is_nothrow_invocable_r_v<bool,const Compare&,const Priority&,const Priority&>,
                  "direct repair requires a statically nonthrowing const comparator");
    static_assert(std::is_copy_constructible_v<Priority> &&
                  std::is_nothrow_move_constructible_v<Priority> &&
                  std::is_nothrow_move_assignable_v<Priority> &&
                  std::is_nothrow_destructible_v<Priority>);
    struct Node {Priority priority;Index id;};
    struct Path {
        std::array<Index,std::numeric_limits<Index>::digits> positions;
        std::size_t n=0;
        void push(std::size_t i) noexcept{assert(n<positions.size());positions[n++]=static_cast<Index>(i);}
    };
    Registry registry_;
    std::pmr::vector<Node> heap_;
    [[no_unique_address]] Compare compare_;
    std::uint64_t shifts_=0,patches_=0;
    static void validate_priority(const Priority& p){
        if constexpr(std::is_floating_point_v<Priority>)
            if(std::isnan(p))throw std::invalid_argument("FastHeapDict: NaN priority");
    }
    static std::size_t parent(std::size_t i) noexcept{return (i-1)/Arity;}
    Path plan_up(std::size_t i,const Priority& p) const {
        Path path{};
        while(i&&compare_(p,heap_[parent(i)].priority)){i=parent(i);path.push(i);}
        return path;
    }
    Path plan_repair(std::size_t i,const Priority& p,std::size_t end) const {
        if(i&&compare_(p,heap_[parent(i)].priority))return plan_up(i,p);
        Path path{};
        while(end>=2&&i<=(end-2)/Arity){
            const auto first=i*Arity+1,stop=first+std::min(Arity,end-first);
            auto best=first;
            for(auto j=first+1;j<stop;++j)
                if(compare_(heap_[j].priority,heap_[best].priority))best=j;
            if(!compare_(heap_[best].priority,p))break;
            path.push(best);i=best;
        }
        return path;
    }
    void commit(std::size_t i,Node&& item,const Path& path) noexcept {
        for(std::size_t j=0;j<path.n;++j){
            heap_[i]=std::move(heap_[path.positions[j]]);
            registry_.set_position(heap_[i].id,static_cast<Index>(i));
            i=path.positions[j];
        }
        heap_[i]=std::move(item);
        registry_.set_position(heap_[i].id,static_cast<Index>(i));
        if constexpr(Instrument)shifts_+=path.n;
    }
    // Direct hole repair: all comparisons are nonthrowing by the class
    // constraint, all moves/position patches are nonthrowing. Unlike the
    // planned path, no temporary path is written or traversed a second time.
    void direct_repair(std::size_t i,Node&& item,std::size_t end) noexcept requires(Direct) {
        const Compare& cmp=compare_;
        std::size_t shifts=0;
        if(i&&cmp(item.priority,heap_[parent(i)].priority)){
            do{
                const auto p=parent(i);
                heap_[i]=std::move(heap_[p]);registry_.set_position(heap_[i].id,static_cast<Index>(i));
                i=p;++shifts;
            }while(i&&cmp(item.priority,heap_[parent(i)].priority));
        }else{
            while(end>=2&&i<=(end-2)/Arity){
                const auto first=i*Arity+1,stop=first+std::min(Arity,end-first);
                auto best=first;
                for(auto j=first+1;j<stop;++j)
                    if(cmp(heap_[j].priority,heap_[best].priority))best=j;
                if(!cmp(heap_[best].priority,item.priority))break;
                heap_[i]=std::move(heap_[best]);registry_.set_position(heap_[i].id,static_cast<Index>(i));
                i=best;++shifts;
            }
        }
        heap_[i]=std::move(item);registry_.set_position(heap_[i].id,static_cast<Index>(i));
        if constexpr(Instrument)shifts_+=shifts;
    }
    Index require_id(const Key& k) const{
        const auto id=registry_.lookup(k).id;
        if(id==nil)throw std::out_of_range("FastHeapDict: key not active");
        return id;
    }
    void replace(Index id,Priority p){
        const auto i=registry_.position(id);
        if constexpr(Direct)direct_repair(i,Node{std::move(p),id},size());
        else{
            const auto path=plan_repair(i,p,size());
            commit(i,Node{std::move(p),id},path);
        }
    }
    void activate(Key key,Priority p,typename Registry::Lookup found){
        if(size()==limit)throw std::length_error("FastHeapDict: heap limit");
        if constexpr(Direct){
            Traits::reserve_geometric(heap_,size()+1);
            const auto start=size();
            const auto id=registry_.insert_new(std::move(key),found,static_cast<Index>(start));
            heap_.push_back({std::move(p),id});
            const Compare& cmp=compare_;
            if(start&&cmp(heap_.back().priority,heap_[parent(start)].priority)){
                Node item=std::move(heap_.back());
                direct_repair(start,std::move(item),size());
            }
        }else{
            const auto path=plan_up(size(),p);
            Traits::reserve_geometric(heap_,size()+1);
            // Registry allocations may throw; logical contents still unchanged.
            const auto start=size();
            const auto id=registry_.insert_new(std::move(key),found,static_cast<Index>(start));
            heap_.push_back({std::move(p),id});
            if(path.n) {
                Node item=std::move(heap_.back());
                commit(start,std::move(item),path);
            }
        }
    }
    void remove_at(std::size_t i){
        const auto id=heap_[i].id;
        const auto last=size()-1;
        if(i!=last){
            if constexpr(Direct){
                Node item=std::move(heap_.back());heap_.pop_back();
                direct_repair(i,std::move(item),last);
            }else{
                const auto path=plan_repair(i,heap_[last].priority,last);
                Node item=std::move(heap_.back());heap_.pop_back();
                commit(i,std::move(item),path);
            }
        }else heap_.pop_back();
        const auto relocation=registry_.erase_known(id);
        if(relocation.from!=nil){
            assert(relocation.position<size()&&heap_[relocation.position].id==relocation.from);
            heap_[relocation.position].id=relocation.to;
            if constexpr(Instrument)++patches_;
        }
    }
public:
    // Construct Registry in-place; allocator resource must outlive the queue.
    template<class... Args>
    explicit EagerRegistryQueue(std::pmr::memory_resource* resource,Compare compare,Args&&... args)
        :registry_(std::forward<Args>(args)...,resource),heap_(resource),compare_(std::move(compare)) {}
    EagerRegistryQueue(const EagerRegistryQueue&)=delete;
    EagerRegistryQueue& operator=(const EagerRegistryQueue&)=delete;
    EagerRegistryQueue(EagerRegistryQueue&&)=delete;
    EagerRegistryQueue& operator=(EagerRegistryQueue&&)=delete;
    struct EntryView { decltype(std::declval<const Registry&>().key(Index{})) key;const Priority& priority; };
    std::size_t size() const noexcept{return heap_.size();}
    bool empty() const noexcept{return heap_.empty();}
    std::size_t resident_size() const noexcept{return registry_.size();}
    std::size_t registry_slots() const noexcept{return registry_.slots();}
    std::size_t heap_capacity()const noexcept{return heap_.capacity();}
    std::size_t slot_capacity()const noexcept{return registry_.record_capacity();}
    std::size_t bucket_count()const noexcept{return registry_.bucket_count();}
    static constexpr std::size_t registry_record_bytes() noexcept requires requires{Registry::record_bytes();}{return Registry::record_bytes();}
    std::size_t vector_bytes()const noexcept{return registry_.vector_bytes()+heap_.capacity()*sizeof(Node);}
    RegistryCounts counts() const noexcept{
        auto c=registry_.counts();c.shifted_entries=shifts_;c.heap_id_patches=patches_;return c;
    }
    void reserve(std::size_t n){
        registry_.reserve(n);Traits::reserve_geometric(heap_,n);
    }
    bool contains(const Key& key) const{return registry_.lookup(key).id!=nil;}
    const Priority& priority(const Key& key) const{return heap_[registry_.position(require_id(key))].priority;}
    std::optional<Priority> try_priority(const Key& key) const {
        const auto id=registry_.lookup(key).id;
        if(id==nil)return std::nullopt;
        return heap_[registry_.position(id)].priority;
    }
    std::pair<Key,Priority> peek()const{
        const auto x=top();return {x.key,x.priority};
    }
    std::optional<std::pair<Key,Priority>> try_peek()const{
        if(empty())return std::nullopt;
        return peek();
    }
    EntryView top() const {
        if(empty())throw std::out_of_range("FastHeapDict: empty top");
        const auto& h=heap_.front();
        return {registry_.key(h.id),h.priority};
    }
    bool insert(Key key,Priority p) requires(!Deferred){
        validate_priority(p);
        const auto found=registry_.lookup(key);
        if(found.id!=nil)return false;
        activate(std::move(key),std::move(p),found);return true;
    }
    bool insert_or_assign(Key key,Priority p) requires(!Deferred){
        validate_priority(p);
        const auto found=registry_.lookup(key);
        if(found.id!=nil){replace(found.id,std::move(p));return false;}
        activate(std::move(key),std::move(p),found);return true;
    }
    // Delay expensive ownership until lookup establishes a missing key.
    // Copy a borrowed key BEFORE activation can reallocate the registry.
    bool insert(const Key& key,Priority p) requires(Deferred){
        validate_priority(p);const auto found=registry_.lookup(key);
        if(found.id!=nil)return false;
        activate(Key(key),std::move(p),found);return true;
    }
    bool insert(Key&& key,Priority p) requires(Deferred){
        validate_priority(p);const auto found=registry_.lookup(key);
        if(found.id!=nil)return false;
        activate(std::move(key),std::move(p),found);return true;
    }
    bool insert_or_assign(const Key& key,Priority p) requires(Deferred){
        validate_priority(p);const auto found=registry_.lookup(key);
        if(found.id!=nil){replace(found.id,std::move(p));return false;}
        activate(Key(key),std::move(p),found);return true;
    }
    bool insert_or_assign(Key&& key,Priority p) requires(Deferred){
        validate_priority(p);const auto found=registry_.lookup(key);
        if(found.id!=nil){replace(found.id,std::move(p));return false;}
        activate(std::move(key),std::move(p),found);return true;
    }
    void update(const Key& k,Priority p){validate_priority(p);replace(require_id(k),std::move(p));}
    void decrease_key(const Key& k,Priority p){
        validate_priority(p);const auto id=require_id(k);
        if(!compare_(p,heap_[registry_.position(id)].priority))throw std::invalid_argument("not improvement");
        replace(id,std::move(p));
    }
    void increase_key(const Key& k,Priority p){
        validate_priority(p);const auto id=require_id(k);
        if(!compare_(heap_[registry_.position(id)].priority,p))throw std::invalid_argument("not worsening");
        replace(id,std::move(p));
    }
    bool erase(const Key& k){
        const auto id=registry_.lookup(k).id;if(id==nil)return false;
        remove_at(registry_.position(id));return true;
    }
    std::pair<Key,Priority> pop(){
        const auto item=top();
        std::pair<Key,Priority> out(item.key,item.priority);
        remove_at(0);return out;
    }
    std::optional<std::pair<Key,Priority>> try_pop(){
        if(empty())return std::nullopt;
        return pop();
    }
    void clear() noexcept{heap_.clear();registry_.clear();}
    // No implicit shrink in ordinary operations. User controls release.
    // Preallocate heap replacement before registry compaction; after the latter
    // succeeds, heap commit only involves nonthrowing node moves.
    void trim_capacity(std::size_t target){
        if(target<size())throw std::invalid_argument("FastHeapDict: trim below size");
        if(target>limit)throw std::length_error("FastHeapDict: trim capacity limit");
        const bool trim_heap=target<heap_.capacity();
        std::pmr::vector<Node> next(heap_.get_allocator());
        if(trim_heap)next.reserve(target);
        registry_.trim_capacity(target);
        if(trim_heap){
            for(auto& node:heap_)next.push_back(std::move(node));
            heap_.swap(next);
        }
    }
    void shrink_to_fit(){trim_capacity(size());}
    // Hysteresis: invoke explicitly at workload boundaries or after deletions.
    // On capacity pressure retain about 2*n record/heap spaces.
    bool trim_if_sparse(){
        if(!(heap_.capacity()>=64&&size()<=heap_.capacity()/4)&&
           !registry_.sparse_for_trim())return false;
        const auto target=size()>limit/2?limit:size()*2;
        trim_capacity(target);
        return true;
    }
    void clear_and_release(){
        clear();shrink_to_fit(); // with zero live elements no replacement allocation
    }
    bool check_invariants() const {
        if(registry_.size()!=size()||!registry_.check_invariants())return false;
        std::size_t occupied=0;
        for(std::size_t id=0;id<registry_.slots();++id){
            auto p=registry_.position(static_cast<Index>(id));
            if(p==nil)continue;
            if(p>=size()||heap_[p].id!=id)return false;
            ++occupied;
        }
        if(occupied!=size())return false;
        for(std::size_t i=0;i<size();++i){
            const auto id=heap_[i].id;
            if(id>=registry_.slots()||registry_.position(id)!=i)return false;
            if(i&&compare_(heap_[i].priority,heap_[parent(i)].priority))return false;
        }
        return true;
    }
};

template<class Key,class Priority,std::size_t Arity=4,class Compare=std::less<Priority>,
         class Hash=std::hash<Key>,class Equal=std::equal_to<Key>,class Index=std::uint32_t,
         bool Instrument=false,bool RobinHood=false,bool Packed=false,bool Direct=false,bool Deferred=false>
class FlatEagerQueue : public EagerRegistryQueue<FlatRegistry<Key,Index,Hash,Equal,Instrument,RobinHood,Packed>,Priority,Arity,Compare,Instrument,Direct,Deferred> {
    using Base=EagerRegistryQueue<FlatRegistry<Key,Index,Hash,Equal,Instrument,RobinHood,Packed>,Priority,Arity,Compare,Instrument,Direct,Deferred>;
public:
    explicit FlatEagerQueue(Compare compare={},Hash hash={},Equal equal={},
                            std::pmr::memory_resource* resource=std::pmr::get_default_resource())
        :Base(resource,std::move(compare),std::move(hash),std::move(equal)) {}
};

template<class Key,class Priority,std::size_t Arity=4,class Compare=std::less<Priority>,
         class Index=std::uint32_t,bool Instrument=false,bool Direct=false>
class DenseEagerQueue : public EagerRegistryQueue<DenseRegistry<Key,Index,Instrument>,Priority,Arity,Compare,Instrument,Direct> {
    using Base=EagerRegistryQueue<DenseRegistry<Key,Index,Instrument>,Priority,Arity,Compare,Instrument,Direct>;
public:
    explicit DenseEagerQueue(std::size_t universe,Compare compare={},
                             std::pmr::memory_resource* resource=std::pmr::get_default_resource())
        :Base(resource,std::move(compare),universe) {}
};
} // namespace fastheapdict::research
