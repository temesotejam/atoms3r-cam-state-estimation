#pragma once
#include <cstdint>
namespace ase {
// Fixed 160x120 Y8 lattice; points are 8x8 top-left coordinates.
struct GridPoint { int16_t x,y; };
struct GridSelection {
    GridPoint points[16];
    uint16_t mask;
    unsigned count() const {
        unsigned n=0;
        for(unsigned i=0;i<16;++i) if(mask&(1u<<i)) ++n;
        return n;
    }
};
struct GridQuality { uint32_t a,c; int32_t b; };
inline bool gridQualityPass(GridQuality q,uint32_t t=1600) {
    // q must come from sixteen 8-bit gradient pairs (or equivalent bounded sums).
    return q.a>=t && q.c>=t && uint64_t(q.a-t)*(q.c-t)>=uint64_t(int64_t(q.b)*q.b);
}
inline uint32_t gridRank(GridQuality q) {
    const uint32_t trace=q.a+q.c;
    const uint64_t ac=uint64_t(q.a)*q.c, bb=uint64_t(int64_t(q.b)*q.b);
    return trace && ac>=bb ? uint32_t((ac-bb)/trace) : 0;
}
// Image interface: valid(), width, height, row(x,y), as in SadImage.
template<class Image>
GridQuality gridQuality(const Image& im,int x,int y) {
    GridQuality q{};
    if(!im.valid() || x<0 || y<0 || x>im.width-8 || y>im.height-8) return q;
    for(int j=1;j<8;j+=2) for(int i=1;i<8;i+=2) {
        const int p=*im.row(x+i,y+j);
        const int gx=p-*im.row(x+i-1,y+j), gy=p-*im.row(x+i,y+j-1);
        q.a+=gx*gx; q.b+=gx*gy; q.c+=gy*gy;
    }
    return q;
}
template<class Image>
GridSelection selectGridFeatures(const Image& im,uint32_t threshold=1600) {
    GridSelection out{};
    if(!im.valid() || im.width!=160 || im.height!=120 || !threshold) return out;
    for(unsigned k=0;k<16;++k) {
        uint32_t best=0;
        for(int j=0;j<9;++j) {
            const int x=4+int(k%4)*40+j%3*12, y=4+int(k/4)*30+j/3*8;
            const auto q=gridQuality(im,x,y);
            if(!gridQualityPass(q,threshold)) continue;
            const auto rank=gridRank(q);
            // Integer rank: ties retain first raster candidate (unlike JS fractional rank).
            if(!(out.mask&(1u<<k)) || rank>best) {
                best=rank; out.points[k]={int16_t(x),int16_t(y)};
                out.mask=uint16_t(out.mask|(1u<<k));
            }
        }
    }
    return out;
}
// Caller owns bank and invalidates reference gate on false. Empty selection
// is not a reference; partial valid sets are accepted atomically, never padded.
// Bank interface: clear(), capture(slot,image,x,y), as in PatchHaloTracker.
template<class Bank,class Image>
bool captureGridFeatures(Bank& bank,const Image& im,const GridSelection& s) {
    bank.clear();
    if(!s.mask || !im.valid() || im.width!=160 || im.height!=120) return false;
    for(unsigned i=0;i<16;++i) if(s.mask&(1u<<i)) {
        if(!bank.capture(i,im,s.points[i].x,s.points[i].y)) {
            bank.clear(); return false;
        }
    }
    return true;
}
}
