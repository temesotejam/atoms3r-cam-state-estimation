// #238: fixed-capacity FP32 block replay, synthetic single-owner candidate.
#define main bridge_reference_main
#include "gyro_bridge_fp32_host.cpp"
#undef main
#include <initializer_list>
#include <limits>
struct Raw { uint32_t id; uint32_t dt; V<float> a,b; bool bad; };
struct Block { uint32_t id; P<float> p; bool bad; };
struct Cost { unsigned steps,composes; };
template<class T> P<T> part(V<T> a,V<T> b,uint32_t dt,uint32_t cut){
    T alpha=(T(cut)+T(dt))/(T(2)*T(dt));
    return step(add(scale(a,T(1)-alpha),scale(b,alpha)),T(dt-cut)*T(1e-6));
}
template<unsigned N,unsigned K> struct History {
    static constexpr unsigned M=(N+K-1)/K+1;
    Raw raw[N]{}; Block blocks[M]{}; P<float> cur=zero<float>();
    uint32_t head=0,epoch=0; bool bad=false;
    bool reset(uint32_t e){if(e<=epoch)return false;epoch=e;head=0;cur=zero<float>();bad=false;return true;}
    bool push(uint32_t e,uint32_t dt,V<float> a,V<float> b,bool gap){
        if(!epoch||e!=epoch||!dt||dt>20000||head>=UINT32_MAX-1)return false;
        for(auto v:{a,b})if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||dot(v,v)>10000.f)return false;
        uint32_t i=++head;raw[(i-1)%N]={i,dt,a,b,gap};bad=bad||gap;
        if(!bad)cur=compose(cur,part(a,b,dt,0));
        if(i%K==0){uint32_t id=i/K;blocks[(id-1)%M]={id,cur,bad};cur=zero<float>();bad=false;}
        return true;
    }
    bool query(uint32_t e,uint32_t first,uint32_t cut,P<float>& out,Cost& cost)const{
        if(!epoch||e!=epoch||!first||first>head||head-first>=N)return false;
        const auto& x=raw[(first-1)%N];if(x.id!=first||cut>=x.dt)return false;
        auto p=zero<float>();Cost c{};uint32_t i=first;
        while(i<=head){
            if((i-1)%K==0&&(i!=first||cut==0)){
                if(head-i+1>=K){uint32_t id=(i-1)/K+1;const auto& b=blocks[(id-1)%M];if(b.id!=id||b.bad)return false;p=compose(p,b.p);++c.composes;i+=K;continue;}
                if(bad)return false;p=compose(p,cur);++c.composes;break;
            }
            const auto& r=raw[(i-1)%N];if(r.id!=i||r.bad)return false;
            p=compose(p,part(r.a,r.b,r.dt,i==first?cut:0));++c.steps;++c.composes;++i;
        }
        out=p;cost=c;return true;
    }
};
template<unsigned N,unsigned K> void run(int hz){
    History<N,K> h;assert(h.reset(1));uint32_t seed=238;uint64_t time=0;V<float> prev{};
    unsigned n=0,reject=0,ms=0,mc=0;double mq=0,mj=0,mb=0,me=0;
    for(unsigned i=1;i<=unsigned(hz*6);++i){
        seed=1664525u*seed+1013904223u;uint32_t dt=uint32_t((.8+.4*double(seed>>8)/16777216)*1e6/hz+.5);
        time+=dt;float t=float(time)*1e-6f;V<float> next={20.f*std::sin(t*8.3f),18.f*std::cos(t*5.1f),12.f+10.f*std::sin(t*3.7f)};
        bool gap=i%307==0;assert(h.push(1,dt,prev,next,gap));prev=next;
        if(time<100000||i%3)continue;
        unsigned first=i;uint32_t left=100000;while(left>h.raw[(first-1)%N].dt){left-=h.raw[(first-1)%N].dt;assert(i-first+1<N&&first>1);--first;}
        uint32_t cut=h.raw[(first-1)%N].dt-left;auto ref=zero<double>(),exact=zero<double>();bool ok=true;
        for(unsigned j=first;j<=i;++j){auto r=h.raw[(j-1)%N];assert(r.id==j);ok=ok&&!r.bad;auto a=cast(r.a),b=cast(r.b);uint32_t c=j==first?cut:0;ref=compose(ref,part(a,b,r.dt,c));exact=compose(exact,part(add(a,V<double>{-.3,.4,0}),add(b,V<double>{-.3,.4,0}),r.dt,c));}
        P<float> p=zero<float>();Cost c={999,999};assert(h.query(1,first,cut,p,c)==ok);
        if(!ok){assert(c.steps==999&&p.q.w==1.f);++reject;continue;}
        ++n;ms=std::max(ms,c.steps);mc=std::max(mc,c.composes);assert(c.steps<=K&&c.composes<=K+(N+K-1)/K+1);
        double j2=0;for(int d=0;d<3;++d){auto v=add(cast(p.j[d]),scale(ref.j[d],-1.));j2+=dot(v,v);}double j=std::sqrt(j2),q=err(cast(p.q),ref.q),b=err(cast(corrected(p,V<float>{.3f,-.4f,0})),corrected(ref,V<double>{.3,-.4,0})),e=err(cast(corrected(p,V<float>{.3f,-.4f,0})),exact.q);
        assert(q<.001&&j<1e-5&&b<.001);mq=std::max(mq,q);mj=std::max(mj,j);mb=std::max(mb,b);me=std::max(me,e);
        assert(!h.query(2,first,cut,p,c));if(i>N)assert(!h.query(1,i-N,0,p,c));
        unsigned full=((first-1)/K+1)*K+1;if(full+K-1<=i){unsigned id=(full-1)/K+1;auto& slot=h.blocks[(id-1)%h.M];auto save=slot;slot.id=0;assert(!h.query(1,first,cut,p,c));slot=save;}
    }
    assert(n&&reject);assert(h.reset(2));P<float> p{};Cost c{};assert(!h.query(1,1,0,p,c)&&!h.query(2,1,0,p,c));
    assert(!h.push(1,1000,prev,prev,false));assert(h.push(2,1000,prev,prev,false));assert(h.query(2,1,0,p,c));
    std::printf("hz=%d K=%u n=%u rejected=%u q=%.9g j=%.9g bias=%.9g exact=%.9g maxSteps=%u maxCompose=%u raw=%zu block=%zu total=%zu\n",hz,K,n,reject,mq,mj,mb,me,ms,mc,sizeof(Raw),sizeof(Block),sizeof(h));
}
int main(){run<25,4>(200);run<25,8>(200);run<25,16>(200);run<125,4>(1000);run<125,8>(1000);run<125,16>(1000);}
