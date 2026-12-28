#include "clone_thermal_quality_latch.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
int main(){
    unsigned cases=0,checks=0,legacyFalse=0,tiltOnly=0,fullRecovered=0;
    auto ck=[&](bool v){++checks;assert(v);};
    for(unsigned continuous=0;continuous<2;++continuous)
    for(unsigned gap=0;gap<2;++gap)
    for(unsigned q=1;q<=3;++q)
    for(unsigned kind=0;kind<4;++kind)
    for(unsigned evidence=0;evidence<2;++evidence)
    for(unsigned oldAnchor=0;oldAnchor<2;++oldAnchor)
    for(unsigned strict=0;strict<2;++strict)
    for(unsigned age: {0u,20u,21u})
    for(unsigned order=0;order<3;++order){
        ++cases;CloneThermalQualityLatch s;
        ck(!s.publish(s.ticket(),true));ck(s.initialize(1,1,100,true));
        const auto old=s.ticket();ck(s.publish(old,true));ck(s.read(old,100,20,strict)==3);
        ck(s.close());ck(!s.publish(old,true));ck(s.read(old,100,20,strict)==0);
        ck(!s.rebase(2,1,100,continuous));ck(s.rebase(2,2,100,continuous));
        const auto before=s.ticket();if(gap)ck(s.gap());
        ck(s.advance(110,static_cast<PoseThermalProvenance>(q)));
        ck(!s.advance(109,PoseThermalProvenance::fresh));
        ck(!s.publish(before,true));if(order==0)ck(!s.publish(old,true));
        const bool ok=kind>=2&&evidence&&!oldAnchor;
        if(kind)ck(s.anchor(static_cast<PoseAnchorEvidence>(kind-1),evidence,oldAnchor?100:110)==ok);
        if(order==1)ck(!s.publish(old,true));
        const auto current=s.ticket();ck(s.publish(current,true));ck(!s.publish(current,false));
        if(order==2)ck(!s.publish(old,true));
        const bool broken=!continuous||gap,full=ok&&kind==3,tilt=ok&&kind==2;
        const unsigned axes=full||!broken?3:tilt?1:0;
        const unsigned out=age>20||(strict&&q>=2&&!full)?0:axes;
        ck(s.read(current,110+age,20,strict)==out);ck(s.read(current,109,20,strict)==0);
        ck(s.read(current,110,0,strict)==0);
        if(broken&&!full&&age<=20&&(!strict||q==1)){++legacyFalse;ck(out!=3);}
        if(out==1)++tiltOnly;
        if(broken&&full&&out==3)++fullRecovered;
        ck(s.advance(120,PoseThermalProvenance::fresh));ck(!s.publish(current,true));
        ck(s.read(current,120,20,strict)==0);const auto next=s.ticket();
        ck(s.publish(next,false));ck(!s.publish(next,true));ck(s.read(next,120,20,strict)==0);
        ck(s.advance(130,PoseThermalProvenance::fresh));const auto final=s.ticket();
        ck(s.publish(final,true));ck(s.read(final,130,20,strict)==(strict&&q>=2&&!full?0:axes));
    }
    ck(cases==3456&&legacyFalse==1080&&tiltOnly==72&&fullRecovered==108);
    CloneThermalQualityLatch edge;ck(edge.initialize(UINT64_MAX,UINT64_MAX,UINT64_MAX-1,true));
    ck(edge.advance(UINT64_MAX,PoseThermalProvenance::fresh));auto t=edge.ticket();
    ck(edge.publish(t,true));ck(edge.read(t,UINT64_MAX,1,true)==3);ck(edge.close());
    ck(!edge.rebase(1,1,UINT64_MAX,true));ck(!edge.initialize(1,1,1,true));
    std::printf("cases=%u checks=%u legacyFalse=%u tiltOnly=%u fullRecovered=%u latch=%zu ticket=%zu\n",cases,checks,legacyFalse,tiltOnly,fullRecovered,sizeof(CloneThermalQualityLatch),sizeof(PoseQualityTicket));
}
