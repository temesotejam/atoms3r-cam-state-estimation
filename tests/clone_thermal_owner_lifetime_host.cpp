#include "clone_thermal_owner_lifetime.hpp"
#include <cassert>
#include <iostream>
#include <type_traits>
#ifdef ASE_LIFETIME_REAL_TYPES
#include "clone_thermal_imu_ingress.hpp"
#include "clone_thermal_stop_fifo.hpp"
#include "clone_thermal_pose_snapshot.hpp"
#else
// Standalone ABI-size fixtures, not substitutes for real integration.
namespace ase {
struct CloneThermalImuRecord {uint64_t epoch,seq,stamp,other[5];};
struct ThermalStopAck {uint64_t epoch,nonce,finalAttemptSeq,finalAttemptStamp;};
struct ThermalPoseSnapshot {uint64_t words[12];};
struct TaggedPosePrediction {uint64_t words[9];};
}
#endif
using namespace ase;
struct GapNotice {uint64_t epoch,stamp;};
struct Completion {uint64_t epoch,revision,generation,stamp;};
template<class T> unsigned exercise(){
    using E=OwnerLifetimeEnvelope<T>;
    static_assert(std::is_trivially_copyable<E>::value,"FIFO compatible");
    static_assert(!std::is_constructible<E,uint64_t,T>::value,"no public retag");
    OwnerLifetimeCounter<> counter;
    OwnerLifetimeHandle handles[16]{};
    E packets[17]{};
    T value{};
    for(unsigned i=0;i<16;++i){handles[i]=counter.issue();assert(handles[i].valid());packets[i]=handles[i].stamp(value);}
    unsigned accepted=0,cases=0;
    for(unsigned i=0;i<17;++i)for(unsigned j=0;j<17;++j){
        auto h=i<16?handles[i]:OwnerLifetimeHandle{};
        const bool expected=i<16&&i==j;
        T out{}; unsigned calls=0;
        assert(packets[j].matches(h)==expected);
        assert(packets[j].copyFor(h,out)==expected);
        assert(packets[j].dispatch(h,[&](const T&){++calls;})==expected);
        assert(calls==unsigned(expected));accepted+=calls;++cases;
    }
    assert(accepted==16);
    // Recreating a counter while old channels exist aliases identities: forbidden.
    OwnerLifetimeCounter<> wrongDomain;
    assert(packets[0].matches(wrongDomain.issue()));
    // A misbehaving producer with the new handle can still launder provenance.
    assert(handles[1].stamp(value).matches(handles[1]));
    std::cout<<sizeof(T)<<" -> "<<sizeof(E)<<" B; "<<cases<<" cases, "<<accepted<<" accepted\n";
    return cases;
}
int main(){
    static_assert(!std::is_copy_constructible<OwnerLifetimeCounter<>>::value,"unique supervisor");
    static_assert(!std::is_move_constructible<OwnerLifetimeCounter<>>::value,"no move");
    static_assert(!std::is_constructible<OwnerLifetimeHandle,uint64_t>::value,"no raw ID");
    unsigned cases=0;
    cases+=exercise<CloneThermalImuRecord>();cases+=exercise<ThermalStopAck>();
    cases+=exercise<ThermalPoseSnapshot>();cases+=exercise<TaggedPosePrediction>();
    cases+=exercise<GapNotice>();cases+=exercise<Completion>();
    OwnerLifetimeCounter<uint8_t> narrow;
    OwnerLifetimeHandle ids[255]{};
    for(auto& h:ids){h=narrow.issue();assert(h.valid());}
    for(unsigned i=0;i<255;++i){auto e=ids[i].stamp(i);
        for(unsigned j=0;j<255;++j){unsigned out=999;assert(e.copyFor(ids[j],out)==(i==j));assert(out==(i==j?i:999));}}
    for(unsigned i=0;i<4;++i)assert(!narrow.issue().valid());
    OwnerLifetimeHandle invalid;
    unsigned out=999;assert(!invalid.stamp(5u).copyFor(invalid,out)&&out==999);
    std::cout<<"PASS: "<<cases<<" channel cases + 65025 counter pairs; counter "<<sizeof(OwnerLifetimeCounter<>)<<" B; handle "<<sizeof(OwnerLifetimeHandle)<<" B\n";
}
