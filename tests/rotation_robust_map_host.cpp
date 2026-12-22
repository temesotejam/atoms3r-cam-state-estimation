#include "rotation_robust_map.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
using namespace ase;
static RotationMapInput sample(unsigned mask){
    RotationMapInput in{};in.refStamp=100000;in.stamp=200000;in.epoch=7;
    in.fx=145;in.fy=152;in.cx=79.5f;in.cy=59.5f;in.count=16;
    for(unsigned i=0;i<16;++i){
        const float u=in.cx+40*(float(i%4)-1.5f),v=in.cy+30*(float(i/4)-1.5f);
        const float x=(u-in.cx)/in.fx,y=(v-in.cy)/in.fy;
        // Independent explicit linear flow: optical-axis rotation .002 rad,
        // common-depth horizontal translation .008,-.004.
        in.points[i]={u,v,u+in.fx*(-.002f*y+.008f),v+in.fy*(.002f*x-.004f)};
        if(mask&(1u<<i)){in.points[i].mU+=4;in.points[i].mV-=3;}
    }
    return in;
}
int main(){
    const auto clean=sample(0);
    auto a=estimateRobustRotationMap(clean);
    auto baseline=estimateRotationMap(clean);
    assert(a.observation.status==RotationMapStatus::candidate);
    assert(a.selectedMask==0xffffu&&a.fitAttempts==5);
    for(unsigned i=0;i<3;++i){
        assert(a.observation.delta[i]==baseline.delta[i]);
        for(unsigned j=0;j<3;++j)assert(a.observation.cov[i][j]==baseline.cov[i][j]);
    }
    const unsigned bad=0x8421u;
    auto in=sample(bad);
    assert(estimateRotationMap(in).status==RotationMapStatus::gate);
    auto b=estimateRobustRotationMap(in);
    assert(b.observation.status==RotationMapStatus::candidate);
    assert(b.selectedMask==uint16_t(0xffffu^bad)&&b.observation.count==12&&b.fitAttempts==5);
    assert(std::fabs(b.observation.delta[2]-.00134090115f)<2e-6f);
    assert(b.observation.fresh(250000,7,50000)&&!b.observation.fresh(250001,7,50000));
    assert(!b.observation.fresh(200000,8,50000));
    auto c=estimateRobustRotationMap(sample(0xffu));
    assert(c.observation.status!=RotationMapStatus::candidate&&c.fitAttempts<=5);
    assert(c.observation.delta[2]==0&&!c.observation.fresh(200000,7,50000));
    in.points[0].mU=std::numeric_limits<float>::quiet_NaN();
    assert(estimateRobustRotationMap(in).observation.status==RotationMapStatus::invalid);
    in=clean;in.count=17;assert(estimateRobustRotationMap(in).observation.status==RotationMapStatus::invalid);
    in=clean;in.count=9;assert(estimateRobustRotationMap(in).observation.status==RotationMapStatus::spread);
    in=clean;in.stamp=in.refStamp;assert(estimateRobustRotationMap(in).observation.status==RotationMapStatus::invalid);
    in=clean;in.stamp=in.refStamp+140001;assert(estimateRobustRotationMap(in).observation.status==RotationMapStatus::invalid);
    in=clean;for(auto& p:in.points)p={80,60,80,60};
    assert(estimateRobustRotationMap(in).observation.status!=RotationMapStatus::candidate);
    std::printf("PASS robust MAP fixtures; clean %.9g rad, four outliers %.9g rad, selected 0x%04x, result %zu B\n",
        double(a.observation.delta[2]),double(b.observation.delta[2]),unsigned(b.selectedMask),sizeof(RobustRotationMapResult));
}
