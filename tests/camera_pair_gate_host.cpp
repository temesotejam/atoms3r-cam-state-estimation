#include "camera_pair_gate.hpp"
#include <cassert>
#include <cstdio>
using G=ase::CameraPairGate;
using R=G::Result;
int main(){
    G g; G::Pair p{};
    assert(g.observe(1,10000,20000,20000,1,p)==R::seed);
    assert(g.observe(4,43000,53000,53000,1,p)==R::candidate);
    assert(p.t0==10000 && p.t1==43000 && p.epoch==1);
    assert(g.observe(4,44000,54000,54000,1,p)==R::bad_sequence);
    assert(g.observe(7,76000,86000,86000,2,p)==R::epoch_changed);
    assert(g.observe(10,109000,119000,119000,2,p)==R::candidate);
    assert(g.observe(13,0,150000,150000,2,p)==R::bad_time);
    assert(g.observe(16,175000,185000,185000,2,p)==R::seed);
    assert(g.observe(19,208000,218000,309000,2,p)==R::stale);
    assert(g.observe(22,241000,251000,251000,0,p)==R::no_epoch);
    assert(g.observe(25,274000,284000,284000,3,p)==R::seed);
    assert(g.observe(28,374000,374000,374000,3,p)==R::candidate);
    assert(g.observe(31,474001,474001,474001,3,p)==R::gap);
    assert(g.observe(34,480000,479999,480000,3,p)==R::bad_time);
    assert(g.observe(37,490000,500000,499999,3,p)==R::bad_time);
    assert(g.observe(40,485000,495000,495000,3,p)==R::seed);
    assert(g.observe(43,484999,495000,495000,3,p)==R::bad_time);
    G steady; unsigned candidates=0;
    for(uint64_t i=1;i<=10000;++i){
        auto r=steady.observe(3*i,33333*i,33333*i+20000,33333*i+20000,1,p);
        candidates+=r==R::candidate;
    }
    assert(candidates==9999);
    std::printf("PASS candidates=%u sizeof_gate=%zu sizeof_pair=%zu\n",candidates,sizeof(G),sizeof(p));
}
