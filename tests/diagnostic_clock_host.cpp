#include "diagnostic_clock.hpp"
#include <cassert>
#include <cstdio>
int main(){
  ase::EventClock g,a,accepted;
  assert(g.age(0)==-1);
  assert(g.mark(0)&&g.age(0)==0);
  assert(!g.mark(0)&&g.mark(5000)&&!g.mark(4000));
  assert(a.mark(2000)&&accepted.mark(2000));
  assert(a.mark(12000)); // observed, but not accepted
  assert(a.age(13000)==1000&&accepted.age(13000)==11000);
  g.clearWindow();
  assert(g.count==0&&g.age(6000)==1000&&g.mark(10000)&&g.maxGap==5000);
  ase::PublishClock p;p.start(0);
  assert(!p.due(9999)&&p.due(10000)&&!p.due(10000));
  assert(p.due(20000)&&p.due(45000)&&!p.due(45000));
  assert(p.skipped==1&&p.maxLate==5000&&p.events.maxGap==25000);
  assert(p.events.count==3&&p.next==50000);
  p.clearWindow();
  assert(p.due(51000)&&p.events.maxGap==6000&&p.maxLate==1000&&p.skipped==0);
  p.start(60000);assert(p.events.age(60000)==-1&&!p.due(69999));
  assert(p.due(70000)&&p.events.count==1);
  std::printf("diagnostic clock PASS; EventClock=%zu PublishClock=%zu bytes\n",sizeof(g),sizeof(p));
}
