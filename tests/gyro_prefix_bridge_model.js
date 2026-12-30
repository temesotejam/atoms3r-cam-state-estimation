// #234 synthetic bounded SO(3) prefix bridge; run node tests/gyro_prefix_bridge_model.js
// Storage-rounded FP32; other JS arithmetic is double. No target timing.
// Quaternion/Jacobian helpers follow repo #232/#233 (no external code).
function model(){
"use strict";
const add=(a,b)=>a.map((v,i)=>v+b[i]), sub=(a,b)=>a.map((v,i)=>v-b[i]), scale=(a,s)=>a.map(v=>v*s), norm=a=>Math.hypot(...a);
const cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
const conj=q=>[q[0],-q[1],-q[2],-q[3]], unit=q=>scale(q,1/norm(q));
const exp=v=>{let t=norm(v);return [Math.cos(t/2),...scale(v,t<1e-10?.5:Math.sin(t/2)/t)]};
const rot=(q,v)=>mul(mul(q,[0,...v]),conj(q)).slice(1);
const dist=(a,b)=>{const d=mul(conj(a),b);return 2*Math.atan2(norm(d.slice(1)),Math.abs(d[0]))*180/Math.PI};
const eye=[[1,0,0],[0,1,0],[0,0,1]], zero=()=>({q:[1,0,0,0],j:eye.map(e=>scale(e,0))});
function compose(a,b){return {q:unit(mul(a.q,b.q)),j:a.j.map((v,i)=>add(rot(conj(unit(b.q)),v),b.j[i]))}}
function segment(a,b){const q=unit(mul(conj(a.q),b.q));return {q,j:b.j.map((v,i)=>sub(v,rot(conj(q),a.j[i])))}}
const f=Math.fround, pack=a=>({q:a.q.map(f),j:a.j.map(c=>c.map(f))});
const cp=(a,b)=>pack(compose(a,b)), sg=(a,b)=>pack(segment(a,b));
function step(w,dt,bias){const v=scale(sub(w,bias),dt),t=norm(v),t2=t*t,A=t<1e-3?.5-t2/24+t2*t2/720:(1-Math.cos(t))/t2,B=t<1e-3?1/6-t2/120+t2*t2/5040:(t-Math.sin(t))/(t2*t);
return {q:exp(v),j:eye.map(e=>scale(add(sub(e,scale(cross(v,e),A)),scale(cross(v,cross(v,e)),B)),-dt))}}
const b0=[.07,-.03,.05],db=[.3,-.4,0],corrected=a=>mul(a.q,exp(a.j.reduce((v,c,i)=>add(v,scale(c,db[i])),[0,0,0])));
let checks=0; const assert=(x,s)=>{checks++;if(!x)throw Error(s)};
function interval(a,b,l,h,bias=b0){const alpha=(l+h)/2;return step(add(scale(a.w,1-alpha),scale(b.w,alpha)),(h-l)*(b.t-a.t)*1e-6,bias)}
class History{
constructor(B){this.B=B;this.r=Array(16);this.n=-1;this.bridge=null;this.block=0;this.p=zero();}
get(i){const v=this.r[i%16];return v&&v.id===i?v:null}
push(t,w,tag,broken=false){const prev=this.get(this.n),id=++this.n;let boundary=false;
if(!prev||prev.tag!==tag||broken){this.block=id;this.p=zero();this.bridge=null;}
else{const next=cp(this.p,pack(interval(prev,{t,w},0,1)));
if(id-this.block===this.B){this.bridge={from:this.block,to:id,tag,p:next};this.block=id;this.p=zero();boundary=true;}
else this.p=next;}
this.r[id%16]={id,t,w,tag,broken,block:this.block,p:this.p};return boundary;}
query(s,e,tag,mode){
if(!Number.isFinite(s)||!Number.isFinite(e)||s<0||e<s||e>this.n||s<Math.max(0,this.n-15))return {status:"range"};
const first=Math.floor(s),last=Math.ceil(e);
for(let i=first;i<=last;i++){const a=this.get(i);if(!a||a.tag!==tag||tag!==this.get(this.n).tag)return {status:"tag"};
if(i>first&&(a.broken||a.t-this.get(i-1).t>20000))return {status:"gap"};}
let out=zero(),exps=0,crossed=false;const lo=Math.ceil(s),hi=Math.floor(e);
const piece=(i,l,h)=>{exps++;out=cp(out,pack(interval(this.get(i),this.get(i+1),l-i,h-i)))};
if(e===s)return {status:"ok",out,exps,crossed};
if(lo>hi){piece(first,s,e);return {status:"ok",out,exps,crossed};}
if(s<lo)piece(lo-1,s,lo);
if(hi>lo){
const a=this.get(lo),b=this.get(hi);
if(a.block===b.block)out=cp(out,sg(a.p,b.p));
else{crossed=true;
if(mode==="fallback"){for(let i=lo;i<hi;i++)piece(i,i,i+1);}
else{const z=this.bridge;if(!z||z.tag!==tag||z.from!==a.block||z.to!==b.block||z.to<=lo||z.to>hi)return {status:"bridge"};
out=cp(out,cp(sg(a.p,z.p),b.p));}
}}
if(e>hi)piece(hi,hi,e);
return {status:"ok",out,exps,crossed};
}}
function direct(h,s,e,bias=b0){let p=zero();for(let i=Math.floor(s);i<Math.ceil(e);i++){const l=Math.max(s,i),r=Math.min(e,i+1);if(r>l)p=compose(p,interval(h.get(i),h.get(i+1),l-i,r-i,bias));}return p;}
const rows=[];let negative=0,brokenExample=0;
for(const hz of [200,1000])for(const B of [16,64,256]){
const h=new History(B);let t=100000,seed=234+hz,tag=1;
const rand=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
let n=0,cross=0,maxJ=0,maxQ=0,maxBias=0,sq=0,maxFallback=0,maxExact=0,maxOldExp=0,maxNewExp=0,totalOld=0,totalNew=0,partial=0,zeroCount=0,rejected=0,negativeBridge=0;
for(let k=0;k<=8*hz;k++){
if(k)t+=Math.round((.8+.4*rand())*1e6/hz);
const sec=t*1e-6;
if(k&&k%997===0)tag++;
const broken=k>0&&k%613===0;
const boundary=h.push(t,[3*Math.sin(1.7*sec)+.5,5*Math.cos(.83*sec),12+4*Math.sin(.37*sec)],tag,broken);
if(k<15)continue;
const ranges=[];
if(k%7===0){const e=k-(rand()<.5?rand():0);const s=Math.max(k-15,e-(1+Math.floor(rand()*14))*rand());ranges.push([s,e],[e,e]);}
if(boundary){for(let len=1;len<=15;len++)ranges.push([k-len,k],[k-len+.25,k]);}
if(h.bridge&&k-h.bridge.to===1){ranges.push([k-1.75,k-.25],[k-1.5,k],[k-1,k]);}
for(const [s,e] of ranges){
const got=h.query(s,e,tag,"bridge"),old=h.query(s,e,tag,"fallback");
let expected=true;for(let i=Math.floor(s);i<=Math.ceil(e);i++){const a=h.get(i);if(!a||a.tag!==tag||(i>Math.floor(s)&&a.broken))expected=false;}
assert((got.status==="ok")===expected&& (old.status==="ok")===expected,"quality oracle");
if(!expected){rejected++;continue;}
const ref=direct(h,s,e),actual=direct(h,s,e,add(b0,db));
const j=norm(got.out.j.flatMap((c,i)=>sub(c,ref.j[i]))),q=dist(got.out.q,ref.q),b=dist(corrected(got.out),corrected(ref)),fb=dist(corrected(old.out),corrected(ref)),exact=dist(corrected(got.out),actual.q);
assert([j,q,b,fb,exact].every(Number.isFinite)&&j<1e-4&&b<.001&&got.exps<=2,"numeric or count");
n++;if(s===e)zeroCount++;if(s%1||e%1)partial++;
maxJ=Math.max(maxJ,j);maxQ=Math.max(maxQ,q);maxBias=Math.max(maxBias,b);sq+=b*b;maxFallback=Math.max(maxFallback,fb);maxExact=Math.max(maxExact,exact);maxOldExp=Math.max(maxOldExp,old.exps);maxNewExp=Math.max(maxNewExp,got.exps);totalOld+=old.exps;totalNew+=got.exps;
if(got.crossed){cross++;assert(old.crossed,"cross accounting");
const saved=h.bridge;h.bridge=null;assert(h.query(s,e,tag,"bridge").status==="bridge","missing bridge accepted");h.bridge={...saved,tag:tag-1};assert(h.query(s,e,tag,"bridge").status==="bridge","wrong bridge tag accepted");h.bridge=saved;negativeBridge+=2;
if(e===k&&s===k-1&&boundary){const bad={...saved,p:h.get(k-1).p};h.bridge=bad;const wrong=h.query(s,e,tag,"bridge");assert(dist(wrong.out.q,ref.q)>.01,"lost boundary interval not detected");h.bridge=saved;brokenExample++;}
}
}
if(k%53===0){assert(h.query(k-16,k,tag,"bridge").status==="range","stale");assert(h.query(k,k+1,tag,"bridge").status==="range","future");assert(h.query(k-1,k,tag-1,"bridge").status!=="ok","old tag");negative+=3;}
}
assert(cross>0&&maxOldExp>=15&&maxNewExp<=2&&rejected>0,"coverage");
rows.push({hz,B,n,cross,partial,zeroCount,rejected,negativeBridge,maxJ,maxQ,maxBias,rmseBias:Math.sqrt(sq/n),maxFallback,maxExact,maxOldExp,maxNewExp,totalOld,totalNew});
}
return {rows,checks,negative,brokenExample};
}
console.log(JSON.stringify(model(),null,2));
