// 114: ideal discrete ACK retry schedule (100 us grid; not an RTOS simulator).
// A reply slot becomes available once and remains available; no task shutdown.
// Run: node tests/clone_ack_retry_schedule.js
function model(){
 const assert=(x)=>{if(!x)throw Error("assert");};
 const gaps=[500,1000,2000,5000], rates=[100,200,500,1000,2000];
 const out=Object.fromEntries(gaps.map(g=>[g,{n:0,baseAttempts:0,gateAttempts:0,gateWakes:0,blockedWakes:0,maxExtraUs:0,maxBlockedAttempts:0}]));
 function simulate(cadence,phase,release,gap,mode){
  let attempts=0,wakes=0,due=0,processed=0;
  for(let t=0;t<=20000;t+=100){
   const hint=t===0||t%1000===0||(t>=phase&&(t-phase)%cadence===0);
   const ready=mode==="base"?hint:mode==="gate"?(hint||t===due):t===due;
   if(!ready)continue;
   ++wakes;
   if(mode!=="base"&&t<due)continue;
   if(!attempts)++processed;
   ++attempts;
   if(t>=release){assert(processed===1);return {attempts,wakes,done:t};}
   due=t+gap;
  }
  throw Error("no ACK");
 }
 for(const g of gaps)for(const c of rates)for(let p=0;p<c;p+=100)for(let r=0;r<=10000;r+=100){
  const b=simulate(c,p,r,g,"base"),a=simulate(c,p,r,g,"gate"),d=simulate(c,p,r,g,"block");
  assert(a.done===d.done&&a.attempts===d.attempts);
  assert(d.attempts===1+Math.ceil(r/g)&&d.done-r>=0&&d.done-r<g);
  assert(d.wakes===d.attempts&&a.wakes>=d.wakes);
  const o=out[g];++o.n;o.baseAttempts+=b.attempts;o.gateAttempts+=a.attempts;o.gateWakes+=a.wakes;o.blockedWakes+=d.wakes;o.maxExtraUs=Math.max(o.maxExtraUs,d.done-r);o.maxBlockedAttempts=Math.max(o.maxBlockedAttempts,d.attempts);
 }
 const sample=["base","gate","block"].map(m=>[m,simulate(100,0,10000,2000,m)]);
 return {out,sample};
}
console.log(JSON.stringify(model(),null,2));
