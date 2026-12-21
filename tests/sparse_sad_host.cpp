#include "sparse_sad.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
using namespace ase;
int main() {
    const int w=160,h=120,s=164,x=72,y=52;
    std::vector<uint8_t> a(s*h),b(s*h);
    SadImage A={a.data(),a.size(),w,h,s},B={b.data(),b.size(),w,h,s};
    uint32_t rng=1234567;
    for (auto& p:a) {rng=rng*1664525u+1013904223u;p=uint8_t(rng>>24);}
    auto shift=[&](int dx,int dy){
        for(int j=0;j<h;++j) for(int i=0;i<w;++i) {
            const int u=i-dx,v=j-dy;
            b[s*j+i]=(u>=0&&u<w&&v>=0&&v<h)?a[s*v+u]:0;
        }
    };
    unsigned count=0,full=0,narrow=0;
    for(int dy=-3;dy<=3;++dy) for(int dx=-3;dx<=3;++dx) {
        shift(dx,dy);
        const auto f=sparseSad(A,B,x,y,x,y,4);
        const auto p=sparseSad(A,B,x,y,x+dx+1,y+dy-1,2);
        assert(f.status==SadStatus::ok && p.status==SadStatus::ok);
        assert(f.x==x+dx && f.y==y+dy && p.x==f.x && p.y==f.y && f.best==0 && p.best==0);
        ++count;full+=f.candidates;narrow+=p.candidates;
    }
    shift(7,-6);
    auto p=sparseSad(A,B,x,y,x+7,y-6,2);
    assert(p.status==SadStatus::ok && p.x==x+7 && p.y==y-6);
    auto f=sparseSad(A,B,x,y,x,y,4);
    assert(f.status!=SadStatus::ok || f.x!=x+7 || f.y!=y-6);
    shift(4,0);assert(sparseSad(A,B,x,y,x,y,4).status==SadStatus::edge);
    assert(sparseSad(A,B,x,y,0,0,2).status==SadStatus::invalid);
    assert(sparseSad(A,B,x,y,std::numeric_limits<int>::max(),y,2).status==SadStatus::invalid);
    SadImage shortA=A;shortA.bytes=1;
    assert(sparseSad(shortA,B,x,y,x,y,2).status==SadStatus::invalid);
    for(auto& v:a)v=42;
    shift(0,0);assert(sparseSad(A,B,x,y,x,y,2).status==SadStatus::weak);
    for(int j=0;j<h;++j) for(int i=0;i<w;++i)a[s*j+i]=uint8_t(((i+j)&1)*255);
    shift(0,0);assert(sparseSad(A,B,x,y,x,y,2).status==SadStatus::ambiguous);
    for(auto& v:a){rng=rng*1664525u+1013904223u;v=uint8_t((rng>>24)/2);}
    shift(0,0);for(auto& v:b)v=uint8_t(v+40);
    assert(sparseSad(A,B,x,y,x,y,2,0).status==SadStatus::residual);
    std::printf("translations=%u full_candidates=%u predicted_candidates=%u pixel_comparisons=%u/%u match_bytes=%zu\n",count,full,narrow,full*64,narrow*64,sizeof(SadMatch));
}
