#include "clone_owner_mailbox.hpp"
#include <cassert>
#include <cstdio>
using ase::OwnerFrameKey;
struct Request { OwnerFrameKey ticket; unsigned payload; };
struct Reply { OwnerFrameKey ticket; unsigned payload; };
template<class T> struct FakeQueue {
    static bool failSend;
    bool full=false; T value{};
    bool init(){return true;}
    bool send(const T& v){if(full||failSend)return false;value=v;full=true;return true;}
    bool peek(T& v){if(!full)return false;v=value;return true;}
    bool receive(T& v){if(!peek(v))return false;full=false;return true;}
};
template<class T> bool FakeQueue<T>::failSend=false;
using Box=ase::CloneOwnerMailbox<Request,Reply,FakeQueue>;
int main(){
    unsigned total=0,timely=0,expired=0,drained=0;
    for(unsigned lag=0;lag<=50000;lag+=5000)
    for(unsigned work=0;work<=60000;work+=5000)
    for(unsigned reset=0;reset<2;++reset)
    for(unsigned timer=0;timer<2;++timer)
    for(unsigned fault=0;fault<4;++fault){
        Box b; assert(b.init()&&b.reset(1));
        Request r={{1,1,100000},123}, got{}; Reply a={r.ticket,456}, out{};
        uint64_t start=100000+lag,end=start+work;
        if(fault&1){FakeQueue<Request>::failSend=true;
            assert(!b.dispatch(r,100000,start,true)&&b.state()==Box::State::idle);
            assert(!b.receive(got));FakeQueue<Request>::failSend=false;}
        assert(b.dispatch(r,100000,start,true));r.payload=999;
        assert(b.receive(got)&&got.payload==123);assert(!b.receive(got));
        assert(!b.reply({{1,2,100000},456}));
        if(reset)assert(b.reset(2));
        if(timer&&end>150000)assert(b.expire(150001)==!reset);
        assert(!b.dispatch({{reset?2ULL:1ULL,2,end},1},end,end,true));
        if(fault&2){FakeQueue<Reply>::failSend=true;assert(!b.reply(a));
            assert(!b.receive(got));assert(b.poll(end,out)==Box::Poll::empty);
            FakeQueue<Reply>::failSend=false;}
        assert(b.reply(a));a.payload=999;assert(!b.reply(a));
        assert(b.poll(start-1,out)==Box::Poll::retry_clock);
        assert(b.state()!=Box::State::idle);
        const auto p=b.poll(end,out);assert(out.payload==456);
        const auto expected=(reset||(timer&&end>150000))?Box::Poll::drained:
            (end>150000?Box::Poll::expired:Box::Poll::timely);
        assert(p==expected&&b.state()==Box::State::idle);
        timely+=p==Box::Poll::timely;expired+=p==Box::Poll::expired;drained+=p==Box::Poll::drained;
        assert(b.poll(end,out)==Box::Poll::empty);
        assert(b.dispatch({{reset?2ULL:1ULL,2,end+1000},7},end+1000,end+1000,true));
        assert(b.receive(got)&&got.payload==7);++total;
    }
    std::printf("cases=%u timely=%u expired=%u drained=%u\n",total,timely,expired,drained);
}
