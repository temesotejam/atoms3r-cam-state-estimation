#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace ase {
// Borrowed Y8 image. Caller keeps it immutable and alive throughout the call.
struct SadImage {
    const uint8_t* data;
    std::size_t bytes;
    int width, height, stride;
    bool valid() const {
        return data && width>=8 && height>=8 && width<=stride &&
               stride<=4096 && height<=4096 &&
               bytes>=std::size_t(height-1)*stride+width;
    }
    bool fits(int x,int y,int side) const {
        return x>=0 && y>=0 && x<=width-side && y<=height-side;
    }
    const uint8_t* row(int x,int y) const { return data+std::size_t(y)*stride+x; }
};
enum class SadStatus : uint8_t { invalid, weak, residual, ambiguous, edge, ok };
struct SadMatch {
    int x, y;
    uint16_t best, second, candidates;
    SadStatus status;
};
// Integer top-left pixel coordinates. Prediction is in destination image coordinates.
// No heap, no whole-frame copy. Conservative: reject incomplete windows and edge minima.
inline SadMatch sparseSad(const SadImage& ref,const SadImage& dst,int x,int y,
                          int px,int py,int r,uint16_t maxSad=1920,
                          uint16_t minGap=64,uint16_t minGradient=128) {
    SadMatch out={0,0,65535,65535,0,SadStatus::invalid};
    if (!ref.valid() || !dst.valid() || r<1 || r>4 || !ref.fits(x,y,8) ||
        px<r || py<r || px>dst.width-8-r || py>dst.height-8-r) return out;
    uint8_t patch[64], tile[256];
    for (int j=0;j<8;++j) std::memcpy(patch+8*j,ref.row(x,y+j),8);
    unsigned gx=0,gy=0;
    for (int j=0;j<8;++j) for (int i=0;i<8;++i) {
        const int p=patch[8*j+i];
        if (i) {const int d=p-patch[8*j+i-1];gx+=d<0?-d:d;}
        if (j) {const int d=p-patch[8*(j-1)+i];gy+=d<0?-d:d;}
    }
    if (gx<minGradient || gy<minGradient) {out.status=SadStatus::weak;return out;}
    const int side=8+2*r;
    for (int j=0;j<side;++j) std::memcpy(tile+side*j,dst.row(px-r,py-r+j),side);
    for (int v=0;v<=2*r;++v) for (int u=0;u<=2*r;++u) {
        unsigned cost=0;
        for (int j=0;j<8;++j) for (int i=0;i<8;++i) {
            const int d=int(patch[8*j+i])-tile[side*(v+j)+u+i];
            cost+=d<0?-d:d;
        }
        ++out.candidates;
        if (cost<out.best) {
            out.second=out.best;out.best=uint16_t(cost);out.x=px-r+u;out.y=py-r+v;
        } else if (cost<out.second) out.second=uint16_t(cost);
    }
    if (out.best>maxSad) out.status=SadStatus::residual;
    else if (out.second==out.best || unsigned(out.second-out.best)<minGap) out.status=SadStatus::ambiguous;
    else if (out.x==px-r || out.x==px+r || out.y==py-r || out.y==py+r) out.status=SadStatus::edge;
    else out.status=SadStatus::ok;
    return out;
}
}
