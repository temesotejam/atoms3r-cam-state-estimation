#pragma once
#include "tilt.hpp"
#include <cstddef>
namespace ase {
inline Quat rotConj(Quat q) {return {q.w,-q.x,-q.y,-q.z};}
inline Quat rotMul(Quat a,Quat b) {
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
            a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
            a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
            a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
// Pinhole undistorted pixels; q0,q1 map IMU -> world, ci maps IMU -> camera.
// Predict a static ray, not a measured rotation. Invalid build clears validity.
struct RotationPrediction {
    float h[9]={}; bool valid=false;
    bool build(Quat q0,Quat q1,Quat ci,float fx,float fy,float cx,float cy) {
        valid=false;
        if (!(fx>0 && fy>0 && std::isfinite(fx) && std::isfinite(fy) &&
              std::isfinite(cx) && std::isfinite(cy)) ||
            !normalize(q0)||!normalize(q1)||!normalize(ci)) return false;
        Quat q=rotMul(rotMul(rotMul(ci,rotConj(q1)),q0),rotConj(ci));
        if(!normalize(q)) return false;
        const float w=q.w,x=q.x,y=q.y,z=q.z;
        const float r[9]={1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y),
            2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x),
            2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)};
        // R*K^-1, then K*(R*K^-1); no library dependency.
        float a[9];
        for(int i=0;i<9;i+=3) {
            a[i]=r[i]/fx;a[i+1]=r[i+1]/fy;
            a[i+2]=r[i+2]-a[i]*cx-a[i+1]*cy;
        }
        for(int j=0;j<3;++j) {
            h[j]=fx*a[j]+cx*a[6+j];
            h[3+j]=fy*a[3+j]+cy*a[6+j];h[6+j]=a[6+j];
        }
        for(float v:h) if(!std::isfinite(v)) return false;
        valid=true;return true;
    }
    bool project(float u,float v,float& outU,float& outV) const {
        if(!valid || !std::isfinite(u)||!std::isfinite(v))return false;
        const float z=h[6]*u+h[7]*v+h[8];
        if(!(z>1e-6f)||!std::isfinite(z))return false;
        const float inv=1.f/z;
        const float a=(h[0]*u+h[1]*v+h[2])*inv,b=(h[3]*u+h[4]*v+h[5])*inv;
        if(!std::isfinite(a)||!std::isfinite(b))return false;
        outU=a;outV=b;return true;
    }
    // 8x8 reference patch center -> integer destination top left.
    // Leave complete search-window checks to sparseSad; never round huge floats.
    bool patch(int x,int y,int width,int height,int& px,int& py,float* centerU=nullptr,float* centerV=nullptr) const {
        if(width<8||height<8||width>4096||height>4096||x<0||y<0||
           x>width-8||y>height-8)return false;
        float u,v;if(!project(x+3.5f,y+3.5f,u,v))return false;
        const float a=std::round(u-3.5f),b=std::round(v-3.5f);
        if(a<0||b<0||a>width-8||b>height-8)return false;
        px=int(a);py=int(b);
        if(centerU)*centerU=u;
        if(centerV)*centerV=v;
        return true;
    }
};
// Single-owner reference. Caller synchronizes access, clears on estimator reset,
// and supplies common-clock observation times (not publication times).
// No extrapolation, no interpolation over gaps > maxGap or rotation >30 deg.
template<std::size_t N> class RotationHistory {
    static_assert(N>=2,"history requires two samples");
    struct Sample {uint64_t t;Quat q;};
    Sample samples_[N]={}; std::size_t next_=0,count_=0;
    const Sample& at(std::size_t i) const {return samples_[(next_+N-count_+i)%N];}
public:
    void clear(){next_=count_=0;}
    bool push(uint64_t t,Quat q) {
        if((count_&&t<=at(count_-1).t)||!normalize(q))return false;
        samples_[next_]={t,q};next_=(next_+1)%N;if(count_<N)++count_;return true;
    }
    bool sample(uint64_t t,uint64_t maxGap,Quat& out) const {
        if(!count_||t<at(0).t||t>at(count_-1).t)return false;
        std::size_t lo=0,hi=count_-1;
        while(lo<hi){const std::size_t mid=lo+(hi-lo)/2;if(at(mid).t<t)lo=mid+1;else hi=mid;}
        const Sample& b=at(lo);if(b.t==t){out=b.q;return true;}
        if(!lo)return false;
        const Sample& a=at(lo-1);const uint64_t dt=b.t-a.t;
        if(dt>maxGap)return false;
        Quat q=b.q;float dot=a.q.w*q.w+a.q.x*q.x+a.q.y*q.y+a.q.z*q.z;
        if(dot<0){q={-q.w,-q.x,-q.y,-q.z};dot=-dot;}
        if(dot<0.965925826f)return false;
        const float k=float(t-a.t)/float(dt),j=1-k;
        q={j*a.q.w+k*q.w,j*a.q.x+k*q.x,j*a.q.y+k*q.y,j*a.q.z+k*q.z};
        if(!normalize(q))return false;
        out=q;return true;
    }
};
}
