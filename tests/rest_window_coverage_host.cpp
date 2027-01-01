#include "rest_window.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace ase;
using S=RestWindow::Status;
int main(){
  unsigned cases=0,early=0,coveredEarly=0,legacyReady=0,coveredReady=0,extraMax=0,shortMax=0;
  // Synthetic host timestamps: 200 Hz gyro; varying accel rate, phase, and tail loss.
  for(unsigned period: {10u,17u,20u})for(unsigned phase=0;phase<period;++phase)
  for(unsigned loss: {0u,10u,20u,30u,40u}){
    ++cases;
    RestWindow oldWin,newWin;oldWin.start(0);newWin.start(0);
    S old=S::collecting,cur=S::collecting;
    unsigned oldTime=0,newTime=0,first=phase,last=phase;
    for(unsigned ms=0;ms<=3001&&(old==S::collecting||cur==S::collecting);++ms){
      const bool g=ms%5==0,a=ms>=phase&&(ms-phase)%period==0&&!(ms>=2000&&ms<2000+loss);
      if(a)last=ms;
      const Vec3 w={0,0,0.008726646f},v={0.5f,0,0.8660254f};
      Quat q;Vec3 b;
      if(old==S::collecting){
        old=oldWin.feed(ms*1000,g,w,a,v,q,b);
        if(old==S::ready){++legacyReady;oldTime=ms;if(last-first<2000){++early;const unsigned deficit=2000-(last-first);if(deficit>shortMax)shortMax=deficit;}}
      }
      if(cur==S::collecting){
        cur=newWin.feedCovered(ms*1000,g,w,a,v,q,b);
        if(cur==S::ready){
          ++coveredReady;newTime=ms;coveredEarly+=last-first<2000;
          assert(last-first>=2000&&g&&ms>=2000);
          assert(std::fabs(b.z-w.z)<1e-7f);
          assert(std::fabs(2*(q.x*q.z-q.w*q.y)-0.5f)<1e-6f);
          AsyncTilt f;assert(f.reset(q,b)&&f.gyro(ms*1000,w));
          AsyncPoseState out;assert(f.snapshot(ms*1000,out)&&out.gyroUs==ms*1000);
          assert(!f.snapshot(ms*1000+20001,out));
        }
      }
    }
    if(cur==S::ready){assert(old==S::ready&&newTime>=oldTime);if(newTime-oldTime>extraMax)extraMax=newTime-oldTime;}
  }
  assert(early>0&&coveredEarly==0&&coveredReady>0);
  std::printf("cases=%u legacy_ready=%u covered_ready=%u legacy_short=%u covered_short=%u max_short_ms=%u max_extra_ms=%u sizeof_rest=%zu sizeof_async=%zu\n",cases,legacyReady,coveredReady,early,coveredEarly,shortMax,extraMax,sizeof(RestWindow),sizeof(AsyncTilt));
}
