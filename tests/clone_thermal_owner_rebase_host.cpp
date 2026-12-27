#include "clone_thermal_owner_rebase.hpp"
#include <cassert>
#include <cstdio>
using namespace ase;
template<class T> struct Queue {
    bool full=false; T item{};
    bool init(){return true;}
    bool send(const T& v){if(full)return false;item=v;full=true;return true;}
    bool peek(T& v){if(!full)return false;v=item;return true;}
    bool receive(T& v){if(!peek(v))return false;full=false;return true;}
};
int main(){
    using R=ThermalOwnerRebase;using H=ThermalHistoryStatus;
    unsigned cases=0;
    for(unsigned mode=0;mode<4;++mode)for(unsigned k=0;k<32;++k){
        const uint64_t t=100000, end=t+5000;
        CloneOwnerTransaction<Queue> tx;
        CloneThermalGyroHistory h;CloneLifecycle clock;
        CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{.03f,-.02f,.01f}};
        CloneCovariance p{};unsigned n=6;uint64_t rev=4;
        for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
        assert(tx.mailbox.init()&&tx.reset(1,m,p,n,clock)&&clock.advance(end));
        assert(h.reset(1));
        ThermalBiasSample old={t,{.001f*float(k),-.01f,.02f}},next={t,{-.02f,.01f,.03f}};
        assert(h.push(1,t,.4f,.2f,.1f,old)&&h.push(1,end,.4f,.2f,.1f,old));
        CloneVisualLinearization l{};for(unsigned i=0;i<3;++i)l.c[i][i]=l.d[i][i]=1;
        CloneUpdateScratch scratch{};CloneCorrection result{};ClonePairInnovationDiagnostic diag{};
        CloneVisualSnapshot req{};CloneOwnerReply ack{};
        auto poll=[&](uint64_t wall){return tx.poll(wall,rev,1,m,p,n,clock,30.f,.5f,1.f,scratch,result,diag);};
        auto go=[&](uint64_t epoch,uint64_t stamp,ThermalBiasSample b,bool ready){
            return rebaseCloneThermalOwner(tx,h,m,p,n,clock,rev,epoch,stamp,1000000,b,1e-6f,ready);
        };
        if(mode){
            assert(tx.dispatch(1,1,end,end,true,rev,1,l,m,p,n,clock));
            assert(tx.mailbox.receive(req));ack.ticket=req.ticket;ack.captured=true;ack.bankSeq=1;
            if(mode==1){assert(tx.mailbox.reply(ack)&&poll(end)==OwnerVisualEvent::seed);}
            else {
                assert(go(2,end,next,true)==R::busy);
                assert(tx.expire(end+50001,m,p,n,clock));
                if(mode==3)assert(tx.mailbox.reply(ack));
                assert(go(2,end,next,true)==R::busy);
                if(mode==2)assert(tx.mailbox.reply(ack));
                assert(poll(end+50002)==OwnerVisualEvent::drained);
            }
        }
        const auto prior=p;const auto q=m.current;const auto bias=m.bias;const auto dim=n;
        const auto ref=clock.referenceSeq();
        auto unchanged=[&](){
            assert(clock.epoch()==1&&clock.time()==end&&clock.referenceSeq()==ref&&n==dim&&rev==4);
            assert(m.bias.x==bias.x&&m.bias.y==bias.y&&m.bias.z==bias.z);
            uint64_t s=0;assert(h.latestTime(1,s)==H::ok&&s==end);
            for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)assert(p.p[i][j]==prior.p[i][j]);
        };
        assert(go(2,end,next,false)==R::admission);unchanged();
        assert(go(1,end,next,true)==R::invariant);unchanged();
        assert(go(2,end-1,next,true)==R::invariant);unchanged();
        auto bad=next;bad.observed=t+1;
        assert(go(2,end,bad,true)==R::history);unchanged();
        rev=UINT64_MAX;assert(go(2,end,next,true)==R::invariant);rev=4;unchanged();
        assert(go(2,end,next,true)==R::ok);
        assert(n==6&&clock.epoch()==2&&clock.time()==end&&clock.referenceSeq()==0&&rev==5);
        assert(q.w==m.current.w&&q.x==m.current.x&&q.y==m.current.y&&q.z==m.current.z);
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)
            assert(p.p[i][j]==(i<6&&j<6?prior.p[i][j]:0.f));
        uint64_t s=0;assert(h.latestTime(1,s)==H::epoch&&h.latestTime(2,s)==H::count);
        assert(!h.push(1,end+5000,.4f,.2f,.1f,old));
        assert(h.push(2,end+5000,.4f,.2f,.1f,next));
        assert(std::fabs((.4f-next.b[0]-m.bias.x)-(.4f-old.b[0]-bias.x))<=1e-6f);
        // Sequence remains monotonic across epochs; seed, never pair.
        assert(clock.advance(end+5000));
        const uint64_t wall=mode>=2?end+50002:end+5000;
        assert(tx.dispatch(2,2,end+5000,wall,true,rev,1,l,m,p,n,clock));
        assert(tx.mailbox.receive(req)&&req.ticket.refSeq==0&&req.ticket.epoch==2);
        ++cases;
    }
    std::printf("thermal owner rebase cases=%u, staging history=%zu B\n",cases,sizeof(CloneThermalGyroHistory));
}
