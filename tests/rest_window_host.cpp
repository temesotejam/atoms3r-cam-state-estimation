#include "rest_window.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
int main(){
  constexpr float rad=0.017453292519943295f;
  using S=RestWindow::Status;
  Quat q;Vec3 bias;
  for(unsigned phase=0;phase<10;++phase){
    RestWindow win;win.start(0);S s=S::collecting;
    unsigned ms=0;
    for(;ms<=2050&&s==S::collecting;++ms){
      s=win.feed(ms*1000,ms%5==0,{0,0,0.5f*rad},ms%10==phase,{0.5f,0,0.8660254f},q,bias);
    }
    assert(s==S::ready&&ms>=2001&&ms<=2021);
    assert(std::fabs(bias.z-0.5f*rad)<1e-7f);
    assert(std::fabs(2*(q.x*q.z-q.w*q.y)-0.5f)<1e-6f);
    AsyncTilt f;assert(f.reset(q,bias));assert(f.gyro((ms-1)*1000,bias));
    assert(f.fresh((ms-1)*1000));assert(!f.fresh((ms-1)*1000+20001));
  }
  RestWindow w;w.start(0);
  assert(w.feed(0,true,{0,0,4*rad},false,{},q,bias)==S::rejected);
  w.start(0);assert(w.feed(0,false,{},true,{0,0,1.2f},q,bias)==S::rejected);
  w.start(0);assert(w.feed(0,true,{},true,{0,0,1},q,bias)==S::collecting);
  assert(w.feed(20001,false,{},false,{},q,bias)==S::rejected);
  w.start(0);assert(w.feed(3000001,false,{},false,{},q,bias)==S::rejected);
  w.start(0);assert(w.feed(0,true,{},false,{},q,bias)==S::collecting);
  assert(w.feed(0,true,{},false,{},q,bias)==S::rejected);
  w.start(0);S s=S::collecting;
  for(unsigned ms=0;ms<=2000&&s==S::collecting;++ms)
    s=w.feed(ms*1000,ms%5==0,{0,0,(ms%10?1.f:-1.f)*rad},ms%10==0,{0,0,1},q,bias);
  assert(s==S::rejected);
  // Counterexample: a constant slow rotation is indistinguishable from gyro bias
  // for these checks. Operator assertion of rest is indispensable.
  w.start(0);s=S::collecting;
  for(unsigned ms=0;ms<=2000&&s==S::collecting;++ms)
    s=w.feed(ms*1000,ms%5==0,{0,0,2*rad},ms%10==0,{0,0,1},q,bias);
  assert(s==S::ready&&std::fabs(bias.z-2*rad)<1e-7f);
  std::printf("10 phases, rejection cases and constant-rotation counterexample PASS; sizeofRestWindow=%zu\n",sizeof(RestWindow));
}
