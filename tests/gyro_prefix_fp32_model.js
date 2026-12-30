// Synthetic FP32 prefix storage/cancellation and ring block reset test.
// Run: node tests/gyro_prefix_fp32_model.js
// SO(3) helpers adapted from this repo's #232 gyro_prefix_bias_model.js.
// Math.fround rounds stored q/J after each compose and query; other JS
// arithmetic and transcendentals are double. NOT bit-exact target FP32.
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

const f=Math.fround, packed=a=>({q:a.q.map(f),j:a.j.map(c=>c.map(f))});
const comp32=(a,b)=>packed(compose(a,b));
const seg32=(a,b)=>packed(segment(a,b));
const db=[0.3,-0.4,0];
const corrected=a=>qmul(a.q,exp(a.j.reduce((v,c,i)=>add(v,scale(c,db[i])),[0,0,0])));
const errJ=(a,b)=>Math.hypot(...a.j.flatMap((c,i)=>sub(c,b.j[i])));
const scalar=[];
for(const hz of [200,1000]){
 let j=0, old=new Float32Array(16);
 const dt=1/hz;
 for(let n=1;n<=3600*hz;n++){
  j=f(j+f(-dt));old[n%16]=j;
  if(n===60*hz||n===600*hz||n===3600*hz){
   const got=f(j-old[(n-15)%16]),truth=-15*dt;
   scalar.push({hz,seconds:n/hz,prefix:j,delta:got,truth,angleErrorDeg:Math.abs(got-truth)*.5*180/Math.PI});
  }
 }
}
const rows=[];
let checks=0;
for(const hz of [200,1000]){
 const dt=1/hz;
 let seed=233+hz;
 const rand=()=>((seed=(Math.imul(1664525,seed)+1013904223)>>>0)/4294967296);
 const states=[0,64,256].map(B=>({B,p:zero(),epoch:0,ring:Array(16),n:0,hit:0,cross:0,maxQ:0,maxJ:0,maxBias:0,sqBias:0,maxExactBias:0}));
 const increments=Array(16);
 for(const a of states)a.ring[0]={id:0,epoch:0,p:a.p};
 for(let n=1;n<=60*hz;n++){
  const t=n*dt;
  const w=[3*Math.sin(t*1.7)+.5, 5*Math.cos(t*.83), 12+4*Math.sin(t*.37)];
  const d=step(w,dt,[0,0,0]); increments[n%16]={id:n,d,w};
  for(const a of states){
   if(a.B&&n%a.B===0){a.p=zero();a.epoch=n;}
   else a.p=comp32(a.p,packed(d));
   a.ring[n%16]={id:n,epoch:a.epoch,p:a.p};
  }
  if(n<15||n%7!==0)continue;
  const len=1+Math.floor(rand()*15),start=n-len;
  let ref=zero(),fallback=zero(),actual=zero();
  for(let k=start+1;k<=n;k++){
   const item=increments[k%16];
   if(item.id!==k)throw Error("raw ring stale");
   ref=compose(ref,item.d);
   fallback=comp32(fallback,packed(item.d));
   actual=compose(actual,step(item.w,dt,db));
  }
  for(const a of states){
   const x=a.ring[start%16],y=a.ring[n%16];
   if(x.id!==start||y.id!==n)throw Error("prefix ring stale");
   const stale=a.ring[(n-16)%16];
   if(n>=16&&stale.id===n-16)throw Error("overwritten slot accepted");
   checks++;
   let got;
   if(x.epoch===y.epoch){got=seg32(x.p,y.p);a.hit++;}
   else{got=fallback;a.cross++;}
   const eq=dist(got.q,ref.q),ej=errJ(got,ref),eb=dist(corrected(got),corrected(ref)),ex=dist(corrected(got),actual.q);
   if(![eq,ej,eb,ex].every(Number.isFinite))throw Error("nonfinite");
   a.n++;a.maxQ=Math.max(a.maxQ,eq);a.maxJ=Math.max(a.maxJ,ej);a.maxBias=Math.max(a.maxBias,eb);a.sqBias+=eb*eb;a.maxExactBias=Math.max(a.maxExactBias,ex);
  }
 }
 for(const a of states){
  if(a.hit+a.cross!==a.n||(!a.B&&a.cross)|| (a.B&&a.maxBias>.01))throw Error("accounting or synthetic reset tolerance");
  rows.push({hz,B:a.B,n:a.n,hit:a.hit,cross:a.cross,maxQ:a.maxQ,maxJ:a.maxJ,maxBias:a.maxBias,rmseBias:Math.sqrt(a.sqBias/a.n),maxExactBias:a.maxExactBias});
 }
}
return {scalar,rows,checks};
}
console.log(JSON.stringify(model(),null,2));
