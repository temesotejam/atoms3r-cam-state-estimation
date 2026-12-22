#include "image_probe.hpp"
#include "locked_camera_pool.hpp"
#include <cassert>
#include <array>
#include <mutex>
#include <iostream>
using namespace ase;
int main(){
    std::array<uint8_t,cameraBytes(false)> img{};
    ImageProbeStats out;
    assert(!imageProbeScan(nullptr,img.size(),out));
    assert(!imageProbeScan(img.data(),img.size()-1,out));
    assert(imageProbeScan(img.data(),img.size(),out)&&out.sum==0&&out.horizontal==0);
    img.fill(255);
    assert(imageProbeScan(img.data(),img.size(),out)&&out.sum==4896000&&out.horizontal==0);
    for(std::size_t y=0;y<cameraHeight;++y)
        for(std::size_t x=0;x<cameraWidth;++x)img[y*cameraWidth+x]=x%2?255:0;
    assert(imageProbeScan(img.data(),img.size(),out)&&out.sum==2448000&&out.horizontal==4865400);
    for(std::size_t y=0;y<cameraHeight;++y)
        for(std::size_t x=0;x<cameraWidth;++x)img[y*cameraWidth+x]=y%2?255:0;
    assert(imageProbeScan(img.data(),img.size(),out)&&out.sum==2448000&&out.horizontal==0);
    using D=ImageProbeDecision;
    assert(imageProbeDecision(9,4,100,199,100)==D::fresh);
    assert(imageProbeDecision(4,4,100,110,100)==D::duplicate);
    assert(imageProbeDecision(3,4,100,110,100)==D::duplicate);
    assert(imageProbeDecision(9,4,100,200,100)==D::stale);
    assert(imageProbeDecision(9,4,101,100,100)==D::stale);
    assert(imageProbeDecision(9,4,0,100,100)==D::stale);
    assert(imageProbeOnTime(100,200,100)&&!imageProbeOnTime(100,201,100));
    assert(!imageProbeOnTime(0,1,100)&&!imageProbeOnTime(101,100,100));
    // Two distinct leased slots plus latest plus writer; hold old images
    // across repeated publications and verify contents are immutable.
    LockedCameraPool<4,2,std::mutex> pool;
    std::array<uint8_t,4*cameraBytes(false)> storage{};
    assert(pool.bind(storage.data(),img.size(),storage.size()));
    img.fill(1);assert(pool.publishCopy(img.data(),img.size(),1,1));
    assert(pool.read(0,[&](const uint8_t* a,std::size_t n,const decltype(pool)::Frame& fa){
        img.fill(2);assert(pool.publishCopy(img.data(),img.size(),2,2));
        assert(pool.read(1,[&](const uint8_t* b,std::size_t m,const decltype(pool)::Frame& fb){
            assert(fb.sequence>fa.sequence+1);
            for(unsigned k=3;k<103;++k){
                img.fill(uint8_t(k));assert(pool.publishCopy(img.data(),img.size(),k,k));
            }
            ImageProbeStats sa,sb;
            assert(imageProbeScan(a,n,sa)&&sa.sum==19200&&sa.horizontal==0);
            assert(imageProbeScan(b,m,sb)&&sb.sum==38400&&sb.horizontal==0);
        }));
    }));
    assert(pool.drained());
    std::cout<<"image probe fixed scan, gate, two leased frames PASS\n";
}
