#include "clone_capture_pending.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
struct Queue {
    CloneCaptureNotice v{}; bool full=false; unsigned reads=0;
    void overwrite(CloneCaptureNotice x){v=x;full=true;}
    bool receive(CloneCaptureNotice& x){++reads;if(!full)return false;x=v;full=false;return true;}
};
int main(){
    using R=CapturePending;
    unsigned cases=0;
    const uint64_t base=uint64_t(1)<<54;
    for(uint64_t age=0;age<=60;++age)for(uint64_t lag=0;lag<=30;++lag)
    for(unsigned mode=0;mode<6;++mode){
        Queue q; CloneCapturePending p;
        const uint64_t wall=base+100, t=wall-age;
        const uint64_t h=cloneCaptureHorizon(wall,lag,wall);
        q.overwrite({mode==1?2u:1u,mode==2?8u:7u,1,t,t+(mode==3?age+1:0)});
        const uint64_t fused=mode==4?t+1:t;
        auto got=p.inspect(q,1,7,wall,h,fused,50,mode==5);
        R expected=mode==4&&age==0?R::clock_fault:(mode==1||mode==2)?R::invalid:
            age>50?R::expired:mode==3?R::future:mode==4?R::past:age<lag?R::future:mode==5?R::busy:R::ready;
        assert(got==expected); assert(p.has()==(got==R::ready||got==R::future));
        if(p.has()){
            q.overwrite({1,7,2,wall+1,wall+1});
            assert(p.advanceLimit(h)==(t<h?t:h));
            assert(p.inspect(q,1,7,wall,h,fused,50,false)==got);
            assert(p.notice().seq==1&&q.full&&q.reads==1);
            p.clear();
            assert(p.inspect(q,1,7,wall,h,fused,50,false)==R::future);
            assert(p.notice().seq==2);
        }
        ++cases;
    }
    CloneCaptureNotice n{}; CloneCaptureTag a{1,7,base};
    assert(makeCloneCaptureNotice(a,a,1,base,base+1,n)&&n.epoch==1);
    assert(!makeCloneCaptureNotice(a,{2,7,base+1},2,base,base+1,n));
    assert(!makeCloneCaptureNotice(a,{1,8,base+1},2,base,base+1,n));
    assert(!makeCloneCaptureNotice(a,a,2,base-1,base+1,n)&&n.seq==1);
    assert(cloneCaptureHorizon(5,10,4)==0&&cloneCaptureHorizon(100,20,70)==70);
    Queue q; CloneCapturePending p;
    q.overwrite({1,7,1,base,base});
    assert(p.inspect(q,1,7,base+1,base-1,base-1,50,false)==R::future);
    assert(p.inspect(q,1,7,base+51,base+20,base-1,50,false)==R::expired&&!p.has());
    std::printf("%u cases; notice=%zu pending=%zu\n",cases,sizeof(CloneCaptureNotice),sizeof(CloneCapturePending));
}
