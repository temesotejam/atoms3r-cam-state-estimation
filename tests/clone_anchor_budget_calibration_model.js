// Research 147: trajectory-level calibration of research 146 anchor only. Synthetic; not firmware.
// Run: node tests/clone_anchor_budget_calibration_model.js
// Helpers from 146, fixed main 36ea2a394ccff201421ad5c3a3746a14d32f7cde
function run147(){
 const dt=.005, steps=12000,seeds=8,D=180/Math.PI,sv=.25/D;
 const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),sc=(a,k)=>a.map(v=>v*k),norm=a=>Math.hypot(...a),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const id=()=>[1,0,0,0],inv=q=>[q[0],-q[1],-q[2],-q[3]],mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const unit=q=>sc(q,1/norm(q)),exp=v=>{const n=norm(v);return n<1e-12?unit([1,...sc(v,.5)]):[Math.cos(n/2),...sc(v,Math.sin(n/2)/n)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=sc(q,-1);const v=q.slice(1),n=norm(v);return n<1e-12?sc(v,2):sc(v,2*Math.atan2(n,q[0])/n)};
 const rot=(q,v)=>mul(mul(q,[0,...v]),inv(q)).slice(1),clamp=(v,m)=>norm(v)>m?sc(v,m/norm(v)):v;
 const gravity=q=>rot(inv(q),[0,0,1]),tilt=(a,b)=>Math.acos(Math.max(-1,Math.min(1,dot(gravity(a),gravity(b)))))*D;
 function align(q,u){const v=gravity(q),axis=cross(u,v),n=norm(axis);if(n<1e-9)return dot(u,v)>0?q:null;return unit(mul(q,exp(sc(axis,Math.atan2(n,dot(u,v))/n))))}
 function rng(seed){let s=seed>>>0;return ()=>{let z=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;z+=((s>>>0)+.5)/4294967296}return z}}

function trial(seed,outage,biasScale){
 const imu=rng(seed),vis=rng(seed^0x9e3779b9),an=rng(seed^0x85ebca6b),sample=(r,k)=>[k*r(),k*r(),k*r()];
 let b=sample(imu,.012*biasScale),ba=[0,0,0],truth=id(),qa=id(),da=id(),ref=null,pending=null,lastVision=0,budget=1;
 const E=new Float64Array(steps),B=new Float64Array(steps);let peak=0,resetError=0;
 for(let k=1;k<=steps;k++){
  const t=k*dt,stop=(t>=24&&t<=26)||(t>=44&&t<=46),rate=stop?[0,0,0]:[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
  const g=[];for(let j=0;j<3;j++){b[j]+=.00031622776601683794*Math.sqrt(dt)*imu();g[j]=rate[j]+b[j]+.015*imu()}
  truth=unit(mul(truth,exp(sc(rate,dt))));
  const h=outage?.25*Math.max(0,Math.min(1,(t-10)/10,(40-t)/10)):0;
  const acc=add(rot(inv(truth),[h,0,1]),sample(an,.015));
  const dqa=exp(sc(sub(g,ba),dt));qa=unit(mul(qa,dqa));da=unit(mul(da,dqa));
  budget=Math.min(100,budget+dt*(t-lastVision<=.25?.33:.58));
  const n=norm(acc);
  if(k===9000&&n>=.9&&n<=1.1){const next=align(qa,sc(acc,1/n));if(next){qa=next;budget=1;resetError=tilt(truth,qa)}}
  const e=tilt(truth,qa);E[k-1]=e;B[k-1]=budget;peak=Math.max(peak,e/budget);
  if(k%20===0){
   if(pending!==null)throw Error("pending");
   const obs=mul(truth,exp(sample(vis,sv/Math.sqrt(2))));
   if(ref)pending={due:k+2,ra:log(mul(inv(mul(inv(ref),obs)),da)),drop:outage&&t>=10&&t<=40};
   ref=obs;da=id();
  }
  if(pending&&pending.due===k){const gain=(1-Math.exp(-.1/8))/.1;
   if(!pending.drop&&norm(pending.ra)<=5/D){ba=clamp(add(ba,sc(pending.ra,gain)),.2);lastVision=t}
   pending=null;
  }
  if(k%200===0&&(!Number.isFinite(e)||Math.abs(norm(qa)-1)>1e-10||norm(ba)>.20000001))throw Error("state");
 }
 return {E,B,peak,resetError};
}
function stats(trials,factor){
 let runs=0,accepted=0,viol=0,covered=0,total=0,resetMax=0,peakMax=0;
 for(const a of trials){
  if(a.peak<=factor)runs++;
  resetMax=Math.max(resetMax,a.resetError);peakMax=Math.max(peakMax,a.peak);
  for(let j=0;j<steps;j++){const bound=a.B[j]*factor;total++;if(a.E[j]<=bound)covered++;if(bound<=8){accepted++;if(a.E[j]>bound)viol++}}
 }
 return {runs,n:trials.length,pointCoverage:covered/total,available:accepted/total,accepted,viol,conditionalViolation:accepted?viol/accepted:null,resetMax,peakMax};
}
const group=(start,n,scale)=>Array.from({length:n},(_,i)=>[trial(start+i,false,scale),trial(start+i,true,scale)]);
const base=group(1,8,1);
const check=stats(base.map(p=>p[0]),1);
if(check.accepted!==57944||check.viol!==12975)throw Error("146 clean anchor regression "+JSON.stringify(check));
const cal=group(1001,40,1),scores=cal.map(p=>Math.max(p[0].peak,p[1].peak)).sort((a,b)=>a-b);
const rank=Math.ceil((scores.length+1)*.95),factor=scores[rank-1];
if(rank!==39||!Number.isFinite(factor)||factor<1)throw Error("quantile");
const report={reference:check,rank,factor,calMax:scores[scores.length-1],steps:steps*2*(8+40+64+32),groups:{}};
for(const [name,start,n,scale] of [["nominal",2001,64,1],["biasShift",3001,32,2]]){
 const pairs=group(start,n,scale);
 const both=(f)=>pairs.filter(p=>Math.max(p[0].peak,p[1].peak)<=f).length;
 const result={n,bothRaw:both(1),bothCalibrated:both(factor)};
 for(const [i,label] of [[0,"clean"],[1,"outage"]]){
  const raw=stats(pairs.map(p=>p[i]),1),calibrated=stats(pairs.map(p=>p[i]),factor);
  if(calibrated.pointCoverage<raw.pointCoverage||calibrated.available>raw.available)throw Error("monotonic");
  result[label]={raw,calibrated};
 }
 report.groups[name]=result;
}
return report;

}
console.log(JSON.stringify(run147(),null,2));
