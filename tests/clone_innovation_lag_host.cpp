#include "clone_innovation_lag.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>
#include <utility>
#include <algorithm>
using clone_lag::Lag;
using S=Lag::Status;
static double batch(const std::vector<std::pair<float,float>>& p) {
  double mx=0,my=0,xx=0,yy=0,xy=0;
  for (auto v:p) { mx+=v.first; my+=v.second; }
  mx/=p.size(); my/=p.size();
  for (auto v:p) { double x=v.first-mx,y=v.second-my; xx+=x*x; yy+=y*y; xy+=x*y; }
  return xy/std::sqrt(xx*yy);
}
int main() {
  std::mt19937 rng(0x53be7a11u);
  std::normal_distribution<float> g(0,1);
  double maxerr=0,fullmean=0,gatemean=0;
  unsigned long inputs=0;
  for (int trial=0;trial<192;++trial) {
    Lag full,gated;
    full.reset(1,2,100000,2000); gated.reset(1,2,100000,2000);
    std::vector<std::pair<float,float>> a,b;
    float f=float(trial/64)*0.5f, e=g(rng),last=0;
    uint64_t t=1000000;
    for (int k=0;k<5000;++k) {
      float en=g(rng),z=(std::sqrt(f)*(en-e)+std::sqrt(2*(1-f)+.0225f)*g(rng))/std::sqrt(2.0225f);
      e=en;
      uint64_t next=t+100000+(k%3)*500;
      if (full.push(1,2,t,next,z)==S::pair) a.emplace_back(last,z);
      if (std::fabs(z)>1) gated.breakChain();
      else if (gated.push(1,2,t,next,z)==S::pair) b.emplace_back(last,z);
      last=z;t=next;++inputs;
    }
    assert(full.count()==4096 && gated.count()==b.size() && a.size()==4096);
    float r=0,s=0;assert(full.rho(r)&&gated.rho(s));
    maxerr=std::max(maxerr,std::fabs(r-batch(a)));
    maxerr=std::max(maxerr,std::fabs(s-batch(b)));
    assert(std::fabs(r-batch(a))<1e-5 && std::fabs(s-batch(b))<1e-5);
    if (trial>=128) { fullmean+=r/64.0;gatemean+=s/64.0; }
  }
  Lag l;float r=9;
  assert(l.push(1,2,0,100,1)==S::wrong_block);
  l.reset(1,2,100,5);
  assert(l.push(1,2,0,100,1)==S::seed);
  assert(l.push(1,2,100,205,2)==S::pair);
  assert(l.push(2,2,205,305,3)==S::wrong_block);
  assert(l.push(1,3,205,305,3)==S::wrong_block);
  assert(l.count()==1);
  assert(l.push(1,2,205,305,3)==S::seed);
  assert(l.push(1,2,100,200,4)==S::stale);
  assert(l.push(1,2,305,405,4)==S::seed);
  assert(l.push(1,2,405,505,std::numeric_limits<float>::quiet_NaN())==S::invalid);
  assert(l.push(1,2,505,605,5)==S::seed);
  assert(l.push(1,2,605,711,6)==S::invalid);
  assert(l.push(1,2,711,811,33)==S::invalid);
  assert(l.push(1,2,900,1000,1)==S::seed);
  assert(l.push(1,2,1000,1100,2)==S::pair);
  assert(l.count()==2);
  l.reset(2,3,100,0);
  assert(l.count()==0 && !l.rho(r) && r==9);
  for (uint64_t k=0;k<4100;++k) l.push(2,3,k*100,(k+1)*100,1);
  assert(l.count()==4096 && !l.rho(r) && r==9);
  assert(l.push(2,3,410000,410100,3)==S::full);
  l.reset(3,3,100,0);
  for (uint64_t k=0;k<100;++k) l.push(3,3,k*100,(k+1)*100,(k%2)?1.0f:-1.0f);
  assert(l.rho(r) && r<-.99999f);
  l.reset(3,3,100,0);
  for (uint64_t k=0;k<100;++k) l.push(3,3,k*100,(k+1)*100,31.0f+float(k%2)*1e-4f);
  assert(!l.rho(r));
  std::printf("inputs=%lu maxerr=%.9g full=%.9g gated=%.9g sizeof=%zu\n",inputs,maxerr,fullmean,gatemean,sizeof(Lag));
}
