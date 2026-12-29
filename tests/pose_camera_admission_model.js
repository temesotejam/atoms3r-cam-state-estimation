"use strict";
// Synthetic integer-time model only; no RTOS or physical accuracy claim.
function experiment(){
  const P=100000, B=4, nominal=4000, guard=1000, N=200;
  function run(kind, scenario){
    let cap=4,good=0,chunks=0,misses=0,late=0,skipped=0,transitions=0,degraded=0,firstMiss=-1,firstCut=-1;
    for(let w=0;w<N;w++){
      const burst=w>=50&&w<100;
      const badTelemetry=scenario==="missing"&&w>=50&&w<60;
      const start=scenario==="late"&&burst?90000:20000;
      const actual=scenario==="overrun"&&burst?30000:nominal;
      const stall=scenario==="contention"&&burst?1200:100;
      let n=0,t=start,wm=0,over=false;
      const limit=kind==="full"?4:kind==="half"?2:cap;
      if(limit<4)degraded++;
      for(let i=0;i<limit;i++){
        if(kind==="adaptive"&&t+nominal+guard>=P)break;
        t+=actual;n++;
        if(stall+100>1000)wm++;
        if(t>=P){over=true;break;}
      }
      if(scenario==="external"&&burst)wm+=2;
      if(over)late++;
      chunks+=n;skipped+=B-n;misses+=wm;
      if(wm&&firstMiss<0)firstMiss=w;
      if(kind==="adaptive"){
        const old=cap;
        if(badTelemetry||wm||over){cap=0;good=0;}
        else if(++good>=5){cap=Math.min(4,cap+1);good=0;}
        if(old!==cap){transitions++;if(cap<old&&firstCut<0)firstCut=w;}
      }
    }
    if(chunks+skipped!==N*B||misses<0||late>N)throw Error("counts");
    return {chunks,misses,late,skipped,transitions,degraded,firstMiss,firstCut};
  }
  const rows={};let checks=0;
  for(const s of ["clean","contention","external","late","overrun","missing"]){
    rows[s]={};for(const k of ["full","half","adaptive"]){rows[s][k]=run(k,s);checks++;}
  }
  if(rows.clean.adaptive.chunks!==800||rows.clean.adaptive.misses!==0)throw Error("clean");checks++;
  if(rows.contention.adaptive.misses>=rows.contention.full.misses||rows.contention.adaptive.firstMiss!==rows.contention.adaptive.firstCut)throw Error("feedback");checks++;
  if(rows.external.adaptive.misses!==rows.external.full.misses)throw Error("external");checks++;
  if(rows.late.adaptive.late!==0||rows.late.full.late===0)throw Error("deadline");checks++;
  if(rows.overrun.adaptive.late===0)throw Error("overrun");checks++;
  if(rows.missing.adaptive.chunks>=rows.clean.adaptive.chunks)throw Error("missing");checks++;
  for(let slack=0;slack<=P;slack++){
    const admit=nominal+guard<slack;
    if(admit!==(slack>=5001))throw Error("strict boundary");
    checks++;
  }
  return {checks,rows};
}
console.log(JSON.stringify(experiment(),null,2));
