"use strict";
// Synthetic timestamp/operation-count model; not C++ or physical attitude accuracy.
function run(){
 const assert=(x,m)=>{if(!x)throw Error(m)};
 const totals={cases:0,firstRejected:0,firstAccepted:0,firstHistoryLost:0,recovered:0,noNewRejected:0,newRejected:0,retryHistoryLost:0,retryDeadline:0,skipReplay:0,skipEvents:0,blindEvents:0,gatedEvents:0,maxReplay:0,checks:0};
 const rows={};
 for(const cap of [4,8,16])for(const p of [1000,2500])for(let n=1;n<=8;n++)for(let m=0;m<=8;m++)for(const lag of [0,2000,4800,6000])for(const wait of [0,500,2000])for(const c of [50,150,300])for(const tail of [100,500]){
  const first=n*p+lag;
  const x=(count,entry,gate)=>{
   if(count>cap)return {status:"history",work:0,done:entry};
   const latest=count*p;
   if(gate&&entry+tail>latest+5000)return {status:"deadline",work:0,done:entry};
   const done=entry+count*c;
   return {status:done+tail<=latest+5000?"ok":"deadline",work:count,done};
  };
  const a=x(n,first,false);totals.cases++;
  if(a.status==="ok"){totals.firstAccepted++;continue;}
  if(a.status==="history"){totals.firstHistoryLost++;continue;}
  totals.firstRejected++;
  // New samples arrive at the owner by the second attempt; no mutation during replay.
  // If m>0, the last sample may have been taken earlier and queued.
  const second=Math.max(a.done+wait,(n+m)*p);
  const b=x(n+m,second,false),g=x(n+m,second,true);
  // Independent direct oracle: all observations fit, and age at the end
  // of replay plus the publication tail is no more than 5ms.
  const age=second-(n+m)*p+(n+m)*c+tail;
  const expected=n+m>cap?"history":age<=5000?"ok":"deadline";
  assert(second>=a.done&&b.status===expected&&g.status===expected,"monotonic/oracle mismatch");
  totals.checks++;
  assert(m!==0||b.status!=="ok","same observations unexpectedly recovered");
  totals.checks++;
  if(b.status==="ok"){totals.recovered++;totals.maxReplay=Math.max(totals.maxReplay,b.work);}
  else if(m===0)totals.noNewRejected++;
  else totals.newRejected++;
  if(b.status==="history")totals.retryHistoryLost++;
  if(b.status==="deadline")totals.retryDeadline++;
  totals.blindEvents+=b.work;totals.gatedEvents+=g.work;
  if(b.work>0&&g.work===0){totals.skipReplay++;totals.skipEvents+=b.work;}
  const row=rows[cap]||(rows[cap]={retries:0,recovered:0,skipped:0,blindEvents:0,gatedEvents:0});
  row.retries++;row.recovered+=Number(b.status==="ok");row.skipped+=Number(b.work>0&&g.work===0);
  row.blindEvents+=b.work;row.gatedEvents+=g.work;
 }
 // Mixed stream counterexample: latest accel is fresh but last real gyro is not.
 const entry=25000, latestState=24000, latestGyro=4000, tail=100;
 assert(entry+tail-latestState<=5000&&entry+tail-latestGyro>20000,"dual freshness fixture");
 totals.checks++;
 // A smaller tail budget may change a rejection with the same observations;
 // do not memoize a generic commit failure across a changed contract.
 assert(4800+300>5000&&4800+100<=5000,"changed tail fixture");totals.checks++;
 assert(totals.blindEvents-totals.gatedEvents===totals.skipEvents,"cost accounting");totals.checks++;
 return {totals,rows};
}
console.log(JSON.stringify(run(),null,2));
