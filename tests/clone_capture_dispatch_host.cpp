#include "clone_pipeline_wake_capture.hpp"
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
    using R=CaptureDispatch;
    constexpr uint64_t base=(uint64_t(1)<<54)+123;
    unsigned cases=0,pairs=0;
    for(unsigned phase=0;phase<101;++phase)for(unsigned mode=0;mode<13;++mode){
        const uint64_t stamp=base+5000+phase*49;
        CloneOwnerTransaction<Queue> tx;
        CloneVisualNominal m={{1,0,0,0},{1,0,0,0},{1,0,0,0},{.01f,-.02f,.03f}};
        CloneCovariance p{};for(unsigned i=0;i<6;++i)p.p[i][i]=.02f;
        CloneLifecycle c;unsigned n=6;uint64_t rev=0;
        CloneAtomicScratch work{};
        assert(tx.mailbox.init()&&tx.reset(1,m,p,n,c)&&c.advance(base));
        CloneGyroHistory h;assert(h.reset(1)&&h.push(1,base,1,0,0));
        if(mode==7)assert(h.push(1,base+4000,0,1,0));
        else {
            assert(h.push(1,base+5000,0,1,0,mode==6));
            assert(h.push(1,base+10000,0,0,1));
        }
        CloneCaptureNotice f={1,1,1,stamp,stamp+100};
        uint64_t horizon=stamp,first=stamp+1000,second=first+100;
        Quat ci={1,0,0,0};
        if(mode==1)horizon=stamp-1;
        if(mode==2)f.epoch=2;
        if(mode==3)f.cal=2;
        if(mode==4)f.receivedUs=first+1;
        if(mode==5)first=stamp+50001;
        if(mode==8)second=stamp+50001;
        if(mode==9)Queue<CloneVisualSnapshot>::fail=true;
        if(mode==10)second=first-1;
        if(mode==11)assert(c.advance(stamp+1));
        if(mode==12)ci={0,0,0,0};
        const auto oldP=p;const auto oldQ=m.current;const auto start=c.time();
        unsigned calls=0;
        auto now=[&](){return calls++?second:first;};
        const R expected[]={R::sent,R::beyond_horizon,R::invalid,R::invalid,
            R::invalid,R::deadline,R::history_fault,R::wait_history,R::deadline,
            R::send_rejected,R::clock_fault,R::past,R::projection};
        unsigned wakes=0;
        auto notify=[&](uint32_t bits){
            assert(bits==CloneWakeBits::request&&n==9&&tx.active.ticket.seq==1&&c.time()==stamp);
            ++wakes;return phase%2==0;
        };
        const auto wake=dispatchCloneCaptureAndWake(notify,f,1,horizon,6000,50000,rev,ci,h,tx,
            m,p,n,c,1e-5f,1e-7f,work,now);
        const auto r=wake.dispatch;
        assert(wakes==unsigned(mode==0)&&wake.notified==(mode==0&&phase%2==0));
        Queue<CloneVisualSnapshot>::fail=false;
        assert(r==expected[mode]);
        const bool advanced=mode==0||mode==8||mode==9||mode==10||mode==12;
        assert(c.time()==(advanced?stamp:start));
        if(!advanced)assert(std::memcmp(&p,&oldP,sizeof p)==0&&
            std::memcmp(&m.current,&oldQ,sizeof oldQ)==0);
        CloneVisualSnapshot req{};
        if(mode==0){
            assert(n==9&&tx.mailbox.receive(req)&&req.ticket.stamp==stamp&&req.ticket.seq==1);
            // Busy capture must not advance the owner or enqueue a new request.
            auto next=f;next.seq=2;next.driverUs=base+10000;next.receivedUs=base+10100;
            auto later=[&](){return base+11000;};
            assert(dispatchCloneCapture(next,1,base+10000,6000,50000,rev,ci,h,tx,
                m,p,n,c,1e-5f,1e-7f,work,later)==R::busy&&c.time()==stamp);
            CloneOwnerReply ack{};ack.ticket=req.ticket;ack.captured=true;ack.bankSeq=1;
            CloneUpdateScratch us{};CloneCorrection corr{};ClonePairInnovationDiagnostic diag{};
            // Keep ACK wall >= first dispatch wall even for the latest phase.
            assert(tx.mailbox.reply(ack)&&tx.poll(base+12000,rev,1,m,p,n,c,
                30.f,.5f,1.f,us,corr,diag)==OwnerVisualEvent::seed);
            auto pairNow=[&](){return base+13000;};
            assert(dispatchCloneCapture(next,1,base+10000,6000,50000,rev,ci,h,tx,
                m,p,n,c,1e-5f,1e-7f,work,pairNow)==R::sent);
            assert(n==12&&tx.mailbox.receive(req)&&req.ticket.refSeq==1&&
                req.ticket.stamp==base+10000&&c.time()==base+10000);
            CloneVisualLinearization direct{};
            assert(cloneBuildPoseLinearization(m.reference,m.current,ci,direct));
            assert(std::memcmp(&direct,&req.linearization,sizeof direct)==0);
            ++pairs;
        }else{
            assert(n==6&&tx.active.ticket.seq==0&&!tx.mailbox.receive(req));
        }
        ++cases;
    }
    std::printf("capture dispatch cases=%u pairs=%u notice=%zu\n",cases,pairs,sizeof(CloneCaptureNotice));
}
