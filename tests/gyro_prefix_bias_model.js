// Independent synthetic SO(3) rotation-only prefix and right-bias Jacobian test.
// Run: node tests/gyro_prefix_bias_model.js
function model(){
"use strict";
const add=(a,b)=>a.map((v,i)=>v+b[i]), sub=(a,b)=>a.map((v,i)=>v-b[i]), scale=(a,s)=>a.map(v=>v*s), norm=a=>Math.hypot(...a), cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const qmul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
const conj=q=>[q[0],-q[1],-q[2],-q[3]], unit=q=>scale(q,1/norm(q));
const exp=v=>{const t=norm(v);return [Math.cos(t/2),...scale(v,t<1e-10?0.5:Math.sin(t/2)/t)]};
const rot=(q,v)=>qmul(qmul(q,[0,...v]),conj(q)).slice(1);
const dist=(a,b)=>{const d=qmul(conj(a),b);return 2*Math.atan2(norm(d.slice(1)),Math.abs(d[0]))*180/Math.PI};
const eye=[[1,0,0],[0,1,0],[0,0,1]], zero=()=>({q:[1,0,0,0],j:eye.map(v=>scale(v,0))});
function compose(a,b){return {q:unit(qmul(a.q,b.q)),j:a.j.map((v,i)=>add(rot(conj(b.q),v),b.j[i]))}}
function segment(a,b){const q=unit(qmul(conj(a.q),b.q));return {q,j:b.j.map((v,i)=>sub(v,rot(conj(q),a.j[i])))}}
function step(w,dt,bias){const v=scale(sub(w,bias),dt),t=norm(v),t2=t*t,A=t<1e-3?0.5-t2/24+t2*t2/720:(1-Math.cos(t))/t2,B=t<1e-3?1/6-t2/120+t2*t2/5040:(t-Math.sin(t))/(t2*t);
return {q:exp(v),j:eye.map(e=>scale(add(sub(e,scale(cross(v,e),A)),scale(cross(v,cross(v,e)),B)),-dt))}}
function mid(w,i,lo,hi){const a=(lo+hi)/2-i;return add(scale(w[i],1-a),scale(w[i+1],a))}
function reference(w,s,e,dt,b){let q=[1,0,0,0];for(let i=Math.floor(s);i<Math.ceil(e);i++){const l=Math.max(i,s),h=Math.min(i+1,e);if(h>l)q=unit(qmul(q,exp(scale(sub(mid(w,i,l,h),b),(h-l)*dt))))}return q}
function cached(w,p,s,e,dt,b){let a=zero();const l=Math.ceil(s),h=Math.floor(e);if(l>h)return step(mid(w,Math.floor(s),s,e),(e-s)*dt,b);
if(s<l)a=compose(a,step(mid(w,l-1,s,l),(l-s)*dt,b));
if(h>l)a=compose(a,segment(p[l],p[h]));
if(e>h)a=compose(a,step(mid(w,h,h,e),(e-h)*dt,b));return a}
let state=232;const rand=()=>((state=(Math.imul(1664525,state)+1013904223)>>>0)/4294967296);
const vec=m=>eye.map(()=>m*(2*rand()-1)), direction=()=>{const v=vec(1);return scale(v,1/norm(v))};
const stats={};let count=0,maxExact=0,maxDerivative=0,partial=0,sameInterval=0,maxRange=0;
for(const hz of [200,400,1000])for(const speed of [2,20])for(let k=0;k<300;k++){
 const dt=1/hz,b=vec(.1),w=Array.from({length:16},()=>vec(speed)),p=[zero()];for(let i=0;i<15;i++)p.push(compose(p[i],step(mid(w,i,i,i+1),dt,b)));
 let s,e;if(k%5===0){s=0;e=15}else if(k%5===1){s=Math.floor(rand()*15)+.1;e=s+.4}else {s=rand()*14;e=s+rand()*(15-s)}
 if(s%1||e%1)partial++;if(Math.floor(s)===Math.floor(e))sameInterval++;maxRange=Math.max(maxRange,e-s);
 const c=cached(w,p,s,e,dt,b), q0=reference(w,s,e,dt,b);maxExact=Math.max(maxExact,dist(c.q,q0));
 const dir=direction(), applyJ=d=>c.j.reduce((v,col,i)=>add(v,scale(col,d[i])),[0,0,0]);
 const tiny=scale(dir,1e-5), dref=reference(w,s,e,dt,add(b,tiny));maxDerivative=Math.max(maxDerivative,dist(qmul(c.q,exp(applyJ(tiny))),dref));
 for(const mag of [.01,.1,.5,2]){const db=scale(dir,mag),q=reference(w,s,e,dt,add(b,db)),pred=qmul(c.q,exp(applyJ(db))),err=dist(pred,q),stale=dist(c.q,q),key=hz+"/"+speed+"/"+mag;const x=stats[key]??(stats[key]={n:0,sq:0,staleSq:0,max:0,staleMax:0});x.n++;x.sq+=err*err;x.staleSq+=stale*stale;x.max=Math.max(x.max,err);x.staleMax=Math.max(x.staleMax,stale);if(stale>mag*(e-s)*dt*180/Math.PI+1e-9)throw Error("stale bias bound");}
 count++;
}
if(maxExact>1e-9||maxDerivative>1e-8)throw Error("prefix/J regression");
for(const x of Object.values(stats)){x.rmse=Math.sqrt(x.sq/x.n);x.staleRmse=Math.sqrt(x.staleSq/x.n);delete x.sq;delete x.staleSq}
return {count,comparisons:count*4,partial,sameInterval,maxRange,maxExact,maxDerivative,stats}
}
console.log(JSON.stringify(model(), null, 2));
