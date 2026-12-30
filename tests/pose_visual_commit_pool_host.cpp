#include "pose_visual_commit.hpp"
#include "locked_camera_pool.hpp"
#include <cassert>
#include <mutex>
#include <cstdio>
using Gate=ase::PoseVisualCommit<std::mutex>;
using Status=Gate::Status;
using Pool=ase::LockedCameraPool<4,2,std::mutex>;
int main(){
    for(unsigned i=0;i<100;++i){
        Pool p;Gate g,other;uint8_t storage[16]{},a[4]={1,2,3,4},b[4]={5,6,7,8};
        Pool::Frame first;
        assert(p.bind(storage,4,16)&&p.publishCopy(a,4,10,11,&first));
        uint64_t t=20;auto clock=[&]{return t;};
        auto work=[&](const uint8_t* v,std::size_t n,uint32_t& out){
            assert(n==4&&!p.drained());out=v[0]+v[3];
            for(unsigned j=0;j<8;++j)assert(p.publishCopy(b,4,12+j,13+j));
            assert(v[0]==1&&v[3]==4);return true;
        };
        assert(g.run(p,0,clock,work,100,50,0)==Status::accepted&&p.drained());
        Gate::Result r;assert(g.snapshot(clock,50,r)&&r.value==5);
        auto simple=[](const uint8_t* v,std::size_t,uint32_t& out){out=*v;return true;};
        assert(other.run(p,1,clock,simple,100,50,0,first.sequence,first.driver_us)==Status::accepted);
        for(unsigned j=0;j<8;++j)assert(p.publishCopy(b,4,20,20));
        Gate exact;assert(exact.run(p,1,clock,simple,100,50,0,first.sequence,first.driver_us)==Status::empty);
        assert(exact.run(p,1,clock,[&](const uint8_t*,std::size_t,uint32_t&){
            exact.stop();assert(!exact.retired()&&!p.drained());return true;
        },100,50,0)==Status::revoked);
        assert(exact.retired()&&p.drained());
    }
    std::puts("PASS actual_pool_cases=100 publishes=1700");
}
