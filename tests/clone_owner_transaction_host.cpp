#include "clone_owner_transaction.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace ase;
template<class T> struct Queue {
    static bool fail;
    bool full=false;T item{};
    bool init(){return true;}
    bool send(const T& x){if(full||fail)return false;item=x;full=true;return true;}
    bool peek(T& x){if(!full)return false;x=item;return true;}
    bool receive(T& x){if(!peek(x))return false;full=false;return true;}
};
template<class T> bool Queue<T>::fail=false;
int main(){
    using E=OwnerVisualEvent;
    unsigned cases=0;
    for(unsigned mode=0;mode<8;++mode)for(unsigned delay=0;delay<11;++delay){
        CloneOwnerTransaction<Queue> tx;
        CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
        CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
        CloneLifecycle clock;unsigned n=6;uint64_t rev=0,epoch=1;
        CloneUpdateScratch scratch{};CloneCorrection result{};ClonePairInnovationDiagnostic diag{};
        CloneVisualLinearization l{};for(unsigned i=0;i<3;++i)l.c[i][i]=l.d[i][i]=1;
        assert(tx.mailbox.init()&&tx.reset(epoch,m,p,n,clock)&&clock.advance(100000));
        auto dispatch=[&](uint64_t seq,uint64_t stamp,uint64_t wall){
            return tx.dispatch(epoch,seq,stamp,wall,true,rev,1,l,m,p,n,clock);
        };
        auto poll=[&](uint64_t wall){
            return tx.poll(wall,rev,1,m,p,n,clock,30.f,.5f,1.f,scratch,result,diag);
        };
        const auto before=p;
        Queue<CloneVisualSnapshot>::fail=true;
        assert(!dispatch(1,100000,105000)&&n==6&&clock.referenceSeq()==0);
        assert(std::memcmp(p.p,before.p,sizeof(p.p))==0&&tx.active.ticket.seq==0);
        Queue<CloneVisualSnapshot>::fail=false;
        assert(dispatch(1,100000,105000)&&n==9);
        CloneVisualSnapshot req{};assert(tx.mailbox.receive(req));
        CloneOwnerReply ack{};ack.ticket=req.ticket;ack.captured=true;ack.bankSeq=1;
        assert(tx.mailbox.reply(ack)&&poll(110000)==E::seed&&clock.referenceSeq()==1);
        assert(clock.advance(200000));
        for(unsigned i=0;i<3;++i)p.p[i][i]+=.001f;
        const auto prior=p;
        Queue<CloneVisualSnapshot>::fail=true;
        assert(!dispatch(2,200000,205000)&&n==9&&clock.referenceSeq()==1);
        assert(std::memcmp(prior.p,p.p,sizeof(p.p))==0);
        Queue<CloneVisualSnapshot>::fail=false;
        assert(dispatch(2,200000,205000)&&n==12&&tx.mailbox.receive(req));
        ack={};ack.ticket=req.ticket;ack.captured=ack.usable=true;ack.bankSeq=2;ack.rank=3;
        for(unsigned i=0;i<3;++i){ack.row[i][i]=10;ack.row[i][3]=.1f;}
        const uint64_t wall=210000+delay*1000;
        E expected=E::accepted;
        if(mode==1){ack.usable=false;expected=E::skipped;}
        if(mode==2){ack.ticket.refSeq=99;expected=E::invalidated;}
        if(mode==3){ack.bankSeq=99;expected=E::invalidated;}
        if(mode==4){assert(tx.expire(250001,m,p,n,clock)&&n==6);expected=E::drained;}
        if(mode==5){assert(tx.reset(++epoch,m,p,n,clock)&&n==6);expected=E::drained;}
        if(mode==6){ack.captured=false;expected=E::invalidated;}
        if(mode==7)expected=E::invalidated;
        if(mode==4||mode==5)assert(!dispatch(3,200000,260000));
        Queue<CloneOwnerReply>::fail=true;assert(!tx.mailbox.reply(ack));
        Queue<CloneOwnerReply>::fail=false;assert(tx.mailbox.reply(ack));
        const uint64_t receipt=mode>=4&&mode!=6?260000:wall;
        assert(poll(receipt)==expected);
        if(expected==E::accepted||expected==E::skipped){
            assert(n==9&&clock.referenceSeq()==2);
            assert(rev==(expected==E::accepted?1u:0u));
        }else{
            assert(n==6&&clock.referenceSeq()==0&&rev==0&&diag.innovation.rank==0);
            for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)
                if(i>=6||j>=6)assert(p.p[i][j]==0);
            assert(clock.advance(300000)&&dispatch(3,300000,305000)&&n==9);
            assert(tx.mailbox.receive(req)&&req.ticket.refSeq==0);
        }
        ++cases;
    }

    // Stop with no visual work, a retained reference, or seed/pair in flight.
    // Stages: before worker receive, after receive, after ACK publication.
    unsigned stops=0;
    for(unsigned kind=0;kind<4;++kind)for(unsigned stage=0;stage<3;++stage)
    for(unsigned late=0;late<2;++late){
        CloneOwnerTransaction<Queue> tx;
        CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{0,0,0}};
        CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
        CloneLifecycle clock;unsigned n=6;uint64_t rev=0;
        CloneUpdateScratch scratch{};CloneCorrection result{};ClonePairInnovationDiagnostic diag{};
        CloneVisualLinearization l{};for(unsigned i=0;i<3;++i)l.c[i][i]=l.d[i][i]=1;
        assert(tx.mailbox.init()&&tx.reset(1,m,p,n,clock)&&clock.advance(100000));
        auto dispatch=[&](uint64_t seq,uint64_t stamp,uint64_t wall){
            return tx.dispatch(1,seq,stamp,wall,true,rev,1,l,m,p,n,clock);
        };
        auto poll=[&](uint64_t wall){
            return tx.poll(wall,rev,1,m,p,n,clock,30.f,.5f,1.f,scratch,result,diag);
        };
        CloneVisualSnapshot req{};CloneOwnerReply ack{};
        auto receive=[&](){
            assert(tx.mailbox.receive(req));ack={};ack.ticket=req.ticket;
            ack.captured=ack.usable=true;ack.bankSeq=req.ticket.seq;ack.rank=3;
            for(unsigned i=0;i<3;++i){ack.row[i][i]=10;ack.row[i][3]=.1f;}
        };
        if(kind>=2){
            assert(dispatch(1,100000,105000));receive();
            assert(tx.mailbox.reply(ack)&&poll(110000)==E::seed);
        }
        const bool flight=kind==1||kind==3;
        if(flight){
            assert(clock.advance(200000)&&dispatch(kind==1?1:2,200000,205000));
            if(stage>=1)receive();
            if(stage==2)assert(tx.mailbox.reply(ack));
        }
        const auto before=p;const auto prior=m;const auto stamp=clock.time();
        assert(tx.stopVisual(m,p,n,clock)&&tx.visualStopped());
        assert(!tx.stopVisual(m,p,n,clock)&&!tx.reset(2,m,p,n,clock));
        assert(!dispatch(3,stamp,210000));
        assert(n==6&&clock.referenceSeq()==0&&clock.epoch()==1&&clock.time()==stamp);
        assert(tx.active.ticket.seq==0);
        if(flight){
            using S=CloneOwnerTransport::State;
            assert(tx.mailbox.state()==S::draining);
            if(stage==0)receive();
            if(stage<2){
                Queue<CloneOwnerReply>::fail=true;assert(!tx.mailbox.reply(ack));
                assert(poll(210000)==E::none);
                Queue<CloneOwnerReply>::fail=false;assert(tx.mailbox.reply(ack));
            }
            assert(poll(204999)==E::retry_clock&&tx.mailbox.state()==S::draining);
            assert(poll(late?260000:220000)==E::drained&&tx.mailbox.state()==S::idle);
        }
        assert(poll(270000)==E::none&&rev==0&&diag.innovation.rank==0);
        assert(n==6&&clock.time()==stamp&&clock.referenceSeq()==0);
        assert(std::memcmp(&m.current,&prior.current,sizeof(m.current))==0);
        assert(std::memcmp(&m.bias,&prior.bias,sizeof(m.bias))==0);
        for(unsigned i=0;i<12;++i)for(unsigned j=0;j<12;++j)
            assert(p.p[i][j]==(i<6&&j<6?before.p[i][j]:0.f));
        assert(clock.advance(stamp+5000)&&!dispatch(4,stamp+5000,280000));
        ++stops;
    }
    std::printf("owner visual stop cases=%u\\n",stops);
    std::printf("owner transaction cases=%u\\n",cases);
}
