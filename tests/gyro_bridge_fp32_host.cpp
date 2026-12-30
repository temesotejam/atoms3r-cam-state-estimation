// #236: pure-float SO(3) prefix/bridge kernel experiment (not production).
#include <cmath>
#include <cstdio>
#include <cassert>
#include <algorithm>
#include <cstdint>

template<class T> struct V { T x,y,z; };
template<class T> V<T> add(V<T> a,V<T> b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
template<class T> V<T> scale(V<T> a,T s){return {a.x*s,a.y*s,a.z*s};}
template<class T> V<T> cross(V<T> a,V<T> b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
template<class T> T dot(V<T> a,V<T> b){return a.x*b.x+a.y*b.y+a.z*b.z;}
template<class T> struct Q {T w; V<T> v;};
template<class T> Q<T> conj(Q<T> q){return {q.w,scale(q.v,T(-1))};}
template<class T> Q<T> mul(Q<T> a,Q<T> b){return {a.w*b.w-dot(a.v,b.v),add(add(scale(a.v,b.w),scale(b.v,a.w)),cross(a.v,b.v))};}
template<class T> Q<T> unit(Q<T> q){T r=T(1)/std::sqrt(q.w*q.w+dot(q.v,q.v));return {q.w*r,scale(q.v,r)};}
template<class T> Q<T> expq(V<T> v){T t=std::sqrt(dot(v,v));return {std::cos(t/T(2)),scale(v,t==T(0)?T(.5):std::sin(t/T(2))/t)};}
template<class T> V<T> rot(Q<T> q,V<T> v){V<T> h=scale(cross(q.v,v),T(2));return add(v,add(scale(h,q.w),cross(q.v,h)));}
template<class T> struct P {Q<T> q; V<T> j[3];};
template<class T> P<T> zero(){return {{T(1),{}},{}};}
template<class T> P<T> compose(P<T> a,P<T> b){P<T> p=zero<T>();p.q=unit(mul(a.q,b.q));for(int i=0;i<3;++i)p.j[i]=add(rot(conj(b.q),a.j[i]),b.j[i]);return p;}
template<class T> P<T> segment(P<T> a,P<T> b){P<T> p=zero<T>();p.q=unit(mul(conj(a.q),b.q));for(int i=0;i<3;++i)p.j[i]=add(b.j[i],scale(rot(conj(p.q),a.j[i]),T(-1)));return p;}
template<class T> P<T> step(V<T> w,T dt){V<T> v=scale(w,dt);T s=dot(v,v),t=std::sqrt(s),a,b;
 if(t<=T(.2)){a=T(.5)+s*(-T(1)/T(24)+s/T(720));b=T(1)/T(6)+s*(-T(1)/T(120)+s/T(5040));}
 else{a=(T(1)-std::cos(t))/s;b=(t-std::sin(t))/(s*t);}
 P<T> p=zero<T>();p.q=unit(expq(v));for(int i=0;i<3;++i){V<T> e={T(i==0),T(i==1),T(i==2)};auto c=cross(v,e);p.j[i]=scale(add(add(e,scale(c,-a)),scale(cross(v,c),b)),-dt);}return p;}
template<class T> Q<T> corrected(P<T> p,V<T> d){return unit(mul(p.q,expq(add(add(scale(p.j[0],d.x),scale(p.j[1],d.y)),scale(p.j[2],d.z)))));}
V<double> cast(V<float> v){return {v.x,v.y,v.z};}
Q<double> cast(Q<float> q){return {q.w,cast(q.v)};}
double err(Q<double> a,Q<double> b){auto q=mul(conj(a),b);return 2*std::atan2(std::sqrt(dot(q.v,q.v)),std::abs(q.w))*180/3.141592653589793;}
struct Entry {int id=-1,block=-1;P<float> p=zero<float>();};
struct Ring {Entry r[16]; P<float> p=zero<float>(),bridge=zero<float>();int block=0,head=0,from=-1,to=-1,B;
 explicit Ring(int b):B(b){r[0].id=0;r[0].block=0;}
 void push(P<float> d){++head;p=compose(p,d);if(head-block==B){bridge=p;from=block;to=head;block=head;p=zero<float>();}auto& e=r[head%16];e.id=head;e.block=block;e.p=p;}
 bool query(int a,int b,P<float>& out)const{if(a<0||a<head-15||b<a||b>head)return false;const auto& x=r[a%16];const auto& y=r[b%16];if(x.id!=a||y.id!=b)return false;if(a==b){out=zero<float>();return true;}if(x.block==y.block)out=segment(x.p,y.p);else{if(from!=x.block||to!=y.block)return false;out=compose(segment(x.p,bridge),y.p);}return true;}
};
int main(){for(int hz:{200,1000})for(int B:{16,64,256}){Ring h(B);V<float> w[16]={};float dt[16]={};unsigned n=0,crossed=0;double mq=0,mj=0,mb=0,me=0;uint32_t seed=236;for(int k=1;k<=hz*10;++k){seed=1664525u*seed+1013904223u;dt[k%16]=(0.8f+0.4f*float(seed>>8)/16777216.f)/float(hz);float t=float(k)/float(hz);w[k%16]={20.f*std::sin(t*1.7f),18.f*std::cos(t*.83f),12.f+10.f*std::sin(t*.37f)};h.push(step(w[k%16],dt[k%16]));for(int len=0;len<=std::min(15,k);++len){int a=k-len;P<float> got;assert(h.query(a,k,got));auto ref=zero<double>(),exact=zero<double>();for(int i=a+1;i<=k;++i){auto v=cast(w[i%16]);double d=dt[i%16];ref=compose(ref,step(v,d));exact=compose(exact,step(add(v,V<double>{-.3,.4,0}),d));}double j=0;for(int i=0;i<3;++i){auto x=add(cast(got.j[i]),scale(ref.j[i],-1.));j+=dot(x,x);}j=std::sqrt(j);double q=err(cast(got.q),ref.q),b=err(cast(corrected(got,V<float>{.3f,-.4f,0})),corrected(ref,V<double>{.3,-.4,0})),e=err(cast(corrected(got,V<float>{.3f,-.4f,0})),exact.q);assert(j<1e-4&&q<.001&&b<.001);mq=std::max(mq,q);mj=std::max(mj,j);mb=std::max(mb,b);me=std::max(me,e);++n;if(h.r[a%16].block!=h.block){++crossed;int save=h.from;h.from=-1;assert(!h.query(a,k,got));h.from=save;}}
 P<float> invalid;assert(!h.query(k-16,k,invalid)&&!h.query(k,k+1,invalid));}
 assert(crossed>0);std::printf("%d %d n=%u cross=%u q=%.9g j=%.9g bias=%.9g exact=%.9g payload=%zu ring=%zu\n",hz,B,n,crossed,mq,mj,mb,me,sizeof(P<float>),sizeof(Ring));}}
