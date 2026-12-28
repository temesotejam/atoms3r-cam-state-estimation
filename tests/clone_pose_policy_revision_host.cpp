#include "clone_pose_policy_revision.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <initializer_list>
using namespace ase;
static const PoseExtrapolationBudget a{.1f,2.f,.2f,.00001f,20000};
static const PoseExtrapolationBudget b{.2f,4.f,.1f,.00002f,10000};
int main(){
    OwnerLifetimeCounter<uint8_t> counter;
    PoseUsePolicy<uint8_t> p(counter);
    PosePolicySnapshot snapshots[255]{};
    unsigned pairs=0, rejected=0;
    assert(!p.capture().valid()&&!p.isCurrent({}));
    for(unsigned i=0;i<255;++i){
        // Same-value update, tighten, relax, and close/reopen all use the
        // same retained counter. Reconstruct the policy in a separate test.
        if(i%7==0)p.close();
        assert(p.replace(i%3==1?b:a));
        snapshots[i]=p.capture();assert(snapshots[i].valid());
        for(unsigned j=0;j<=i;++j){
            const bool same=i==j;
            assert(p.isCurrent(snapshots[j])==same);
            ++pairs;if(!same)++rejected;
        }
        auto invalid=a;invalid.maxAgeUs=0;
        assert(!p.replace(invalid)&&p.isCurrent(snapshots[i]));
        invalid=a;invalid.rateError=std::numeric_limits<float>::quiet_NaN();
        assert(!p.replace(invalid)&&p.isCurrent(snapshots[i]));
    }
    assert(!p.replace(a)&&!p.capture().valid());
    for(const auto& s:snapshots)assert(!p.isCurrent(s));
    assert(!p.replace(a));
    OwnerLifetimeCounter<> boot;
    PosePolicySnapshot stale;
    {PoseUsePolicy<> first(boot);assert(first.replace(a));stale=first.capture();}
    PoseUsePolicy<> second(boot);assert(second.replace(a));
    assert(!second.isCurrent(stale));
    PoseUsePolicy<> parallel(boot);assert(parallel.replace(a));
    assert(!second.isCurrent(parallel.capture()));
    unsigned useCases=0, prepared=0, committed=0, staleRejected=0;
    for(unsigned h:{0u,1000u,5000u})for(unsigned d:{0u,1000u,5000u})
    for(unsigned event=0;event<5;++event){
        assert(second.replace(a));const auto old=second.capture();
        const Vec3 rate{2,3,4};const uint64_t t=100000;
        PoseExtrapolation pred{};assert(extrapolatePose({1,0,0,0},rate,t,t,t+h,3,old.budget(),pred));
        float bound=-1;
        const bool ok=poseUseBound(pred,rate,t,t+h+d,old.budget(),old.budget(),bound);
        assert(ok&&bound>=0);++prepared;
        if(event==1)assert(second.replace(a));
        if(event==2)assert(second.replace(b));
        if(event==3){assert(second.replace(b));assert(second.replace(a));}
        if(event==4)second.close();
        const bool authorized=second.isCurrent(old);
        assert(authorized==(event==0));
        if(authorized)++committed;else ++staleRejected;
        ++useCases;
    }
    std::printf("pairs=%u rejected=%u useCases=%u prepared=%u committed=%u staleRejected=%u snapshot=%zu policy=%zu counter=%zu\n",
        pairs,rejected,useCases,prepared,committed,staleRejected,sizeof(PosePolicySnapshot),sizeof(PoseUsePolicy<>),sizeof(OwnerLifetimeCounter<>));
}
