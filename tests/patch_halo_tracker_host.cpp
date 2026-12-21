#include "patch_halo_tracker.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
#include <vector>
using namespace ase;
int main() {
    const int W=160,H=120,S=164;
    std::vector<uint8_t> a(S*H),b(S*H);
    SadImage A={a.data(),a.size(),W,H,S},B={b.data(),b.size(),W,H,S};
    uint32_t seed=1234567;
    auto fill=[&](std::vector<uint8_t>& v){for(int y=0;y<H;++y)for(int x=0;x<W;++x){seed=seed*1664525u+1013904223u;v[y*S+x]=uint8_t(seed>>24);}};
    PatchHaloTracker bank; HaloPrediction pred[16]={}; HaloBatch result;
    unsigned correct=0,wideCorrect=0,rejected=0,work=0,wideWork=0,retries=0,peak=0;
    for(int dy=-3;dy<=3;++dy)for(int dx=-3;dx<=3;++dx){
        fill(a);fill(b);bank.clear();
        for(int y=0;y<H;++y)for(int x=0;x<W;++x){int u=x+dx,v=y+dy;if(u>=0&&u<W&&v>=0&&v<H)b[v*S+u]=a[y*S+x];}
        for(unsigned i=0;i<16;++i){
            int x=16+int(i%4)*34,y=12+int(i/4)*24;
            assert(bank.capture(i,A,x,y));
            int ex=i<10?int(i%3)-1:(i%2?2:3),ey=i<10?int((i+1)%3)-1:0;
            pred[i]={x+dx+ex,y+dy+ey,true};
            auto wide=sparseSad(A,B,x,y,pred[i].x,pred[i].y,4);
            assert(wide.status==SadStatus::ok && wide.x==x+dx && wide.y==y+dy);
            ++wideCorrect;wideWork+=wide.candidates;
        }
        // Source storage may be overwritten after capture: no borrowed reference remains.
        for(auto& p:a)p=0;
        bank.track(B,pred,result,99);
        assert(result.retries==4 && result.candidates<=1124 && result.accepted==14);
        unsigned sum=0;
        for(unsigned i=0;i<16;++i){
            const auto& t=result.points[i];sum+=t.candidates;
            if(t.status==HaloStatus::ok){auto s=bank.slot(i);assert(t.forward.x==s->x+dx && t.forward.y==s->y+dy && t.backward.x==2 && t.backward.y==2);++correct;}
            else{assert(t.status==HaloStatus::quota);++rejected;}
        }
        assert(sum==result.candidates);work+=sum;retries+=result.retries;if(sum>peak)peak=sum;
        bank.track(B,pred,result,0);assert(result.retries==0&&result.accepted==10);
    }
    assert(correct==686&&wideCorrect==784&&rejected==98&&work==52626&&wideWork==63504&&retries==196&&peak==1074);
    // Bounds, inactive slots and source invalidation.
    assert(!bank.capture(0,A,std::numeric_limits<int>::min(),0));assert(!bank.slot(0));
    assert(!bank.capture(16,A,20,20));assert(!bank.capture(0,A,W-9,20));
    SadImage shortA=A;shortA.bytes=1;assert(!bank.capture(0,shortA,20,20));
    bank.clear();bank.track(B,pred,result);assert(result.candidates==0&&result.accepted==0);
    // Reproduce the local cycle-consistency counterexample and a reverse rejection.
    fill(a);fill(b);assert(bank.capture(0,A,32,32));
    auto paste=[&](const SadImage& src,int x,int y,int u,int v){for(int j=0;j<8;++j)std::memcpy(b.data()+(v+j)*S+u,src.row(x,y+j),8);};
    paste(bank.slot(0)->view(),2,2,92,65);pred[0]={92,65,true};
    bank.track(B,pred,result);assert(result.points[0].status==HaloStatus::ok); // wrong physical point can pass
    for(int j=0;j<12;++j)for(int i=0;i<12;++i)a[(30+j)*S+30+i]=uint8_t(20+i*8+j*10+((i*7+j*3)%5));
    assert(bank.capture(0,A,32,32));fill(b);paste(bank.slot(0)->view(),3,2,70,50);pred[0]={70,50,true};
    bank.track(B,pred,result);assert(result.points[0].status==HaloStatus::reverse&&result.points[0].backward.x==3);
    for(auto& p:a)p=100;
    assert(bank.capture(0,A,32,32));bank.track(B,pred,result);assert(result.points[0].forward.status==SadStatus::weak&&result.retries==0);
    pred[0]={std::numeric_limits<int>::max(),0,true};bank.track(B,pred,result);assert(result.points[0].forward.status==SadStatus::invalid&&result.candidates==0);
    std::printf("correct=%u/%u rejected=%u candidates=%u/%u retries=%u peak=%u bank_bytes=%zu batch_bytes=%zu pred_bytes=%zu\n",correct,wideCorrect,rejected,work,wideWork,retries,peak,sizeof(bank),sizeof(result),sizeof(pred));
}
