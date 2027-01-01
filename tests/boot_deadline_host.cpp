#include "boot_deadline.hpp"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>
using namespace ase;
int main() {
  unsigned cases=0, accepted=0, entryBad=0, lateBad=0, lateOverrun=0;
  for(uint64_t start:{uint64_t(0),uint64_t(1000000),UINT64_MAX-3000000})
  for(uint64_t r:{2000000u,2990000u,3000000u})
  for(uint64_t h:{2000000u,2000020u,2990000u,3000000u})
  for(int d:{-1,0,1,10,19,20,21,9999,10000,19999,20000,20001})
  for(uint64_t prep:{0u,10u,20u,100u,200u,1000u})
  for(uint64_t tail:{0u,10u,20u,21u,100u}) {
    // wide integer oracle, not part of embedded implementation.
    using W=__int128;
    W entry=W(start)+r+d, late=entry+prep, pub=late+tail;
    W end=W(start)+h, ready=W(start)+r;
    if(entry<0 || pub>UINT64_MAX) continue;
    W deadline=end;
    if(W(start)+3000000<deadline)deadline=W(start)+3000000;
    if(ready+20000<deadline)deadline=ready+20000;
    bool entryOK=entry>=ready&&entry<=deadline;
    bool expected=late>=ready&&late+20<=deadline;
    bool actual=bootDeadline(start,uint64_t(end),uint64_t(ready),uint64_t(late),20);
    assert(actual==expected);
    bool onTime=entryOK&&pub<=deadline;
    ++cases;
    if(entryOK&&!onTime)++entryBad;
    if(entryOK&&actual){++accepted;if(!onTime){if(tail<=20)++lateBad;else ++lateOverrun;}}
  }
  unsigned expiryCases=0;
  for(uint64_t start:{uint64_t(0),uint64_t(1000000),UINT64_MAX-3000000})
  for(uint64_t r:{2000000u,2990000u,3000000u})
  for(uint64_t h:{2000000u,2000020u,2990000u,3000000u})
  for(bool pending:{false,true})
  for(int64_t dt:{-1,0,1,1999999,2000000,2000001,2019999,2020000,2020001,2999999,3000000,3000001}) {
    using W=__int128;
    W now=W(start)+dt, end=W(start)+h, ready=W(start)+r;
    if(now<0||now>UINT64_MAX)continue;
    bool expected=now<start||now>end||now>W(start)+3000000||
      (pending&&(now<ready||now>ready+20000));
    assert(bootExpired(start,uint64_t(end),uint64_t(ready),uint64_t(now),pending)==expected);
    ++expiryCases;
  }
  assert(!bootDeadline(0,UINT64_MAX,0,0,UINT64_MAX));
  assert(!bootDeadline(100,2000100,2000000,99,0));
  assert(!bootDeadline(0,2000000,2000001,2000000,0));
  assert(lateBad==0);
  std::printf("expiryCases=%u\n",expiryCases);
  std::printf("cases=%u lateAccepted=%u entryBad=%u boundedLateBad=%u overrunLateBad=%u\n",cases,accepted,entryBad,lateBad,lateOverrun);
}
