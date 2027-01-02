"use strict";
// Scalar ZOH thought experiment; no hardware measurements. Node.js or V8.
function trial(){
 const check=(x)=>{if(!x)throw new Error("invariant")};
 const rows={};let cases=0, accepted=0,wrongSkip=0,skipOk=0,physicalSkip=0,overflow=0,late=0,maxErr=0,physical=0,maxReplay=0;
 const rates=[i=>200,i=>i%2?300:-300,i=>50*i,i=>-200];
 // Initial accepted gyro at t=0 with held=0. r subsequent commits refused.
 for(const dt of [1000,2500,5000])for(let r=1;r<=8;r++)
 for(const cap of [1,2,4,8,16])for(const cost of [50,150,300])
 for(const lag of [0,3000,4800])for(const rate of rates)for(const loss of [false,true]){
  cases++;const n=r+1,tail=100, events=[];
  for(let i=1;i<=n;i++)if(!(loss&&i===1))events.push({seq:i,t:i*dt,w:rate(i)});
  const truth=Array.from({length:r},(_,i)=>rate(i+1)*dt/1e6).reduce((a,b)=>a+b,0);
  const skip=n*dt<=20000&&lag+cost+tail<=5000;
  if(skip){if(loss)physicalSkip++;else{skipOk++;const err=Math.abs(truth);if(err>1e-10)wrongSkip++;maxErr=Math.max(maxErr,err);}}
  const buf=events.slice(-cap);
  let continuous=!loss, seq=0,t=0,w=0,angle=0;
  for(const e of buf){
   if(e.seq!==seq+1||e.t-t>20000){continuous=false;break;}
   angle+=w*(e.t-t)/1e6;t=e.t;w=e.w;seq=e.seq;
  }
  continuous=continuous&&seq===n;
  const fresh=lag+buf.length*cost+tail<=5000;
  const ok=continuous&&fresh;
  const oracle=!loss&&n<=cap&&lag+n*cost+tail<=5000;
  check(ok===oracle);
  if(ok){check(Math.abs(angle-truth)<1e-10);accepted++;maxReplay=Math.max(maxReplay,n);}
  else if(loss)physical++;
  else if(n>cap)overflow++;
  else late++;
  if(!loss){const row=rows[cap]||(rows[cap]={cases:0,ok:0});row.cases++;row.ok+=Number(ok);}
 }
 check(cases===accepted+overflow+late+physical);
 return {cases,accepted,wrongSkip,skipOk,physicalSkip,overflow,late,maxErr,physical,maxReplay,rows};
}
console.log(JSON.stringify(trial(),null,2));
