"use strict";
// Synthetic low-FPS retry model; no firmware dependencies.
function run(){
const check=(v,m)=>{if(!v)throw Error(m)};
const policies=["strict","blind","bounded"];
const scenarios=["clean","transient","quality","hard","ambiguous"];
function trial(period,phase,age,scenario,policy){
 const N=100, W=100000, cost=12000, delay=5000, start=20000;
 let lastRequested=0,lastApplied=0,lastStamp=-1,seen=0,attempts=0,terminal=false,reason="",work=0,accepted=0,duplicates=0,recovered=0,coverage=0,oldWindow=0,late=0,blocked=0,maxAge=0, maxGap=0,lastFinish=null;
 let used=new Set(), counts=new Map(), intervals=[];
 for(let w=0;w<N;w++){
  const now=w*W+start,end=(w+1)*W;
  if(now<phase+delay)continue;
  const seq=1+Math.floor((now-phase-delay)/period), stamp=phase+(seq-1)*period;
  if(seq!==seen){seen=seq;attempts=0;terminal=false;reason="";}
  if(now+cost>=end||now+cost-stamp>=age){late++;continue;}
  if(policy==="strict"&&seq<=lastRequested)continue;
  if(policy==="bounded"&&(seq<=lastApplied||terminal||attempts>=2))continue;
  // All policies share hard permission; hard veto is before image work, after request.
  lastRequested=seq;
  if(scenario==="hard"&&attempts===0&&reason!=="hard"){reason="hard";blocked++;continue;}
  const prior=attempts; attempts++;work++;counts.set(seq,(counts.get(seq)||0)+1);
  if(scenario==="quality"){terminal=true;reason="quality";continue;}
  if(scenario==="transient"&&prior===0){reason="transient";continue;}
  // Ambiguous completion: effect already happened, ACK lost. Treat as terminal
  // without crediting a confirmed observation; do not refresh reported freshness.
  if(scenario==="ambiguous"&&prior===0){used.add(seq);terminal=true;reason="ambiguous";continue;}
  if(used.has(seq))duplicates++;
  used.add(seq);accepted++;
  if(prior>0||reason==="hard")recovered++;
  if(w*W>stamp)oldWindow++;
  const finish=now+cost;
  check(finish<end&&finish-stamp<age,"time");
  if(policy==="bounded")check(seq>lastApplied&&stamp>lastStamp,"watermark");
  lastApplied=seq;lastStamp=stamp;
  maxAge=Math.max(maxAge,finish-stamp);
  if(lastFinish!==null)maxGap=Math.max(maxGap,finish-lastFinish);lastFinish=finish;
  intervals.push([finish,Math.min(N*W,stamp+age)]);
 }
 let right=0;
 for(const [l,r] of intervals){coverage+=Math.max(0,r-Math.max(l,right));right=Math.max(right,r);}
 if(policy==="bounded"){
  check(duplicates===0,"duplicate");
  check([...counts.values()].every(x=>x<=2),"frame cap");
  check(scenario!=="quality"||[...counts.values()].every(x=>x===1),"terminal quality");
  check(scenario!=="ambiguous"||accepted===0,"ambiguous not credited");
 }
 return {accepted,work,duplicates,recovered,oldWindow,coveragePct:coverage/(N*W)*100,late,blocked,maxAge,maxGap};
}
let total=0, compare=0, samples={}, aggregate={};
for(const period of [33333,100000,150000,250000,500000])
for(const phase of [0,10000,30000,60000,90000])
for(const age of [80000,150000,300000])
for(const scenario of scenarios){
 const rs=policies.map(p=>trial(period,phase,age,scenario,p)); total++;
 const [a,b,c]=rs; check(c.duplicates===0&&c.work<=b.work,"bounded vs blind");
 check(c.accepted>=a.accepted,"strict acceptance");
 if(scenario==="clean")check(c.accepted===a.accepted&&c.work===a.work,"clean equivalence");
 compare+=3;
 for(let i=0;i<3;i++){const k=policies[i];const t=aggregate[k]||(aggregate[k]={work:0,accepted:0,duplicates:0,recovered:0});for(const f of Object.keys(t))t[f]+=rs[i][f];}
 if(period===250000&&phase===0&&age===300000)samples[scenario]=Object.fromEntries(policies.map((p,i)=>[p,rs[i]]));
}
return {conditions:total,runs:compare,aggregate,samples};
}
console.log(JSON.stringify(run(),null,2));
