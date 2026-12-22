#include "grid_feature_selector.hpp"
#include "patch_halo_tracker.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace ase;
int main(){
    const int W=160,H=120,S=176;
    std::vector<uint8_t> im(S*H,100), dst(S*H,100);
    const SadImage a={im.data(),im.size(),W,H,S}, b={dst.data(),dst.size(),W,H,S};
    PatchHaloTracker bank;
    assert(selectGridFeatures(a).mask==0);
    // Non-wrapping low-contrast ramp.
    for(int y=0;y<H;++y)for(int x=0;x<W;++x)im[y*S+x]=uint8_t(x/2+y);
    assert(selectGridFeatures(a).mask==0);
    uint32_t rng=123456789;
    auto random=[&](){rng=rng*1664525u+1013904223u;return uint8_t(rng>>24);};
    unsigned checked=0;
    for(unsigned trial=0;trial<100;++trial){
        for(auto& v:im)v=random();
        for(unsigned k=0;k<16;++k)for(int j=0;j<9;++j){
            auto q=gridQuality(a,4+int(k%4)*40+j%3*12,4+int(k/4)*30+j/3*8);
            double lam=(double(q.a)+q.c-std::hypot(double(q.a)-q.c,2.0*q.b))/2;
            assert(gridQualityPass(q)==(lam>=1600));
            auto r=gridRank(q);
            assert(r<=lam+1e-6 && r+1>=lam/2-1e-6);
            ++checked;
        }
        assert(selectGridFeatures(a).mask==65535);
    }
    for(auto& v:im)v=100;
    for(unsigned k: {0u,15u}){
        const int x=4+int(k%4)*40, y=4+int(k/4)*30;
        for(int j=0;j<8;++j)for(int i=0;i<8;++i)im[(y+j)*S+x+i]=random();
    }
    auto s=selectGridFeatures(a);
    assert(s.mask==0x8001 && s.count()==2);
    assert(captureGridFeatures(bank,a,s));
    for(unsigned i=0;i<16;++i)assert(bool(bank.slot(i))==bool(s.mask&(1u<<i)));
    for(int y=1;y<H;++y)for(int x=0;x<W-1;++x)dst[(y-1)*S+x+1]=im[y*S+x];
    HaloPrediction pred[16]={};
    for(unsigned i=0;i<16;++i)if(s.mask&(1u<<i))pred[i]={s.points[i].x,s.points[i].y,true};
    HaloBatch result{}; bank.track(b,pred,result);
    assert(result.accepted==2 && result.candidates==100);
    for(unsigned i:{0u,15u})assert(result.points[i].forward.x==s.points[i].x+1 && result.points[i].forward.y==s.points[i].y-1);
    auto invalid=s;invalid.points[15].x=159;
    assert(!captureGridFeatures(bank,a,invalid));
    for(unsigned i=0;i<16;++i)assert(!bank.slot(i));
    assert(captureGridFeatures(bank,a,s));
    assert(!captureGridFeatures(bank,a,GridSelection{}));
    for(unsigned i=0;i<16;++i)assert(!bank.slot(i));
    auto shortImage=a;shortImage.bytes=10;
    assert(selectGridFeatures(shortImage).mask==0);
    assert(selectGridFeatures(a,0).mask==0);
    std::printf("grid selector PASS eigen checks=%u partial=%u candidates=%u selection_bytes=%zu\n",checked,s.count(),unsigned(result.candidates),sizeof(GridSelection));
}
