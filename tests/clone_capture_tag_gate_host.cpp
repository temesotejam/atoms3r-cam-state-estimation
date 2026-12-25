#include "clone_capture_tag_gate.hpp"
#include <cassert>
#include <atomic>
#include <mutex>
#include <thread>
#include <cstdio>
using Gate=ase::CloneCaptureTagGate<std::mutex>;
using ase::CloneCaptureTag;
using ase::CloneCaptureNotice;
static constexpr uint64_t base=uint64_t(1)<<54;
int main(){
    for(unsigned mode=0;mode<4;++mode){
        for(uint64_t k=1;k<=1000;++k){
            Gate g;CloneCaptureTag t{9,k,base+k},out{};CloneCaptureNotice n{};
            assert(g.readyToConfigure()&&!g.beginCapture(out)&&!g.snapshot().epoch);
            assert(g.activate(t)&&!g.activate(t));
            assert(g.beginCapture(out)&&out.cal==k&&!g.beginCapture(out));
            if(mode==0){assert(g.finishCapture(1,t.sinceUs,t.sinceUs,n)&&n.cal==k);}
            else if(mode==1){assert(!g.finishCapture(1,t.sinceUs-1,t.sinceUs,n));}
            else if(mode==2){assert(g.abortCapture()&&!g.abortCapture());}
            else {
                assert(g.requestChange()&&!g.readyToConfigure()&&!g.snapshot().epoch);
                assert(!g.activate({9,k+1,t.sinceUs+1}));
                assert(!g.finishCapture(1,t.sinceUs,t.sinceUs,n));
            }
            if(mode!=3)assert(g.requestChange());
            assert(g.readyToConfigure()&&!g.beginCapture(out));
            assert(!g.activate(t)&&!g.activate({8,k+1,t.sinceUs+1}));
            assert(!g.activate({9,k+1,t.sinceUs}));
            assert(g.activate({9,k+1,t.sinceUs+1}));
            assert(g.beginCapture(out)&&out.cal==k+1);
            assert(!g.finishCapture(1,t.sinceUs,t.sinceUs+1,n));
            assert(g.requestChange()&&g.activate({10,0,t.sinceUs+2}));
            assert(g.snapshot().epoch==10);
        }
    }
    Gate g;assert(g.activate({1,3,base+1}));
    std::atomic<bool> done{false};std::atomic<unsigned> attempts{0};
    std::thread producer([&]{
        CloneCaptureTag t{};CloneCaptureNotice n{};
        do {
            if(g.beginCapture(t)){
                assert(t.cal==3*t.epoch&&t.sinceUs==base+t.epoch);
                ++attempts;
                if(g.finishCapture(t.epoch,t.sinceUs,t.sinceUs,n)){
                    assert(n.epoch==t.epoch&&n.cal==t.cal&&n.driverUs==t.sinceUs);
                }
            }else std::this_thread::yield();
        }while(!done.load());
    });
    while(!attempts.load())std::this_thread::yield();
    for(uint64_t e=2;e<=20001;++e){
        assert(g.requestChange());
        while(!g.readyToConfigure())std::this_thread::yield();
        assert(!g.snapshot().epoch);
        assert(g.activate({e,3*e,base+e}));
    }
    done=true;producer.join();
    std::printf("capture tag gate PASS: 4000 boundary cases, 20000 concurrent transitions, sizeof=%zu\n",sizeof(Gate));
}
