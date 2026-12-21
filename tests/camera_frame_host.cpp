#include "camera_frame.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
int main() {
    int sentinel=0;
    for(bool yuv : {false,true}) {
        const auto n=ase::cameraBytes(yuv);
        assert(n==(yuv?38400u:19200u));
        assert(ase::cameraFrameOK(&sentinel,160,120,n,true,yuv));
        assert(!ase::cameraFrameOK(nullptr,160,120,n,true,yuv));
        assert(!ase::cameraFrameOK(&sentinel,320,120,n,true,yuv));
        assert(!ase::cameraFrameOK(&sentinel,160,119,n,true,yuv));
        assert(!ase::cameraFrameOK(&sentinel,160,120,n-1,true,yuv));
        assert(!ase::cameraFrameOK(&sentinel,160,120,n+1,true,yuv));
        assert(!ase::cameraFrameOK(&sentinel,160,120,n,false,yuv));
    }
    std::puts("camera frame contract PASS");
}
