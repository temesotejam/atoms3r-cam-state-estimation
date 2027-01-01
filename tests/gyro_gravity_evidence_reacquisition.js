// #266 FP64 scalar synthetic evidence sensitivity; node tests/gyro_gravity_evidence_reacquisition.js
function experiment(){
 const N=512,hz=200,dt=1/hz,steps=1000,rad=Math.PI/180,deg=1/rad,R=.004**2,P0=.03**2,Q=.001**2*dt,gate=3.841458821;
 const arms=["hard","unrestricted","oracle","iid5","burst5","missing"], scenarios=["clean","persistent","release"],rows=[];
 let trajectories=0,propagations=0,updates=0,checks=0;
 function check(ok,msg){checks++;if(!ok)throw Error(msg)}
 function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296}}
 function simulate(sd,scenario,arm,trial){
  const u=rng((0x619d2601^Math.imul(trial+1,0x85ebca6b))>>>0),v=rng((0x4b19de13^Math.imul(trial+1,0x9e3779b9))>>>0);
  const g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
  const truth=sd*g(), burst=v()<.05;
  let x=0,p=P0,reject=0,confirm=0,age=0,flag=false,flagN=0,activeN=0,falseEvidence=0,dirtyAccept=0,dirtyRescue=0,rescues=0,peak=0,first=null,releaseRecover=null,lastBad=0,unflaggedBad=0;
  for(let k=1;k<=steps;k++){
   const gyro=.001/Math.sqrt(dt)*g();x+=gyro*dt;p+=Q;propagations++;
   if(k%20)continue;
   updates++;const j=k/20,t=j/10,active=scenario!=="clean"&&j>=5&&(scenario==="persistent"||j<=25);
   const w=v(),noise=.004*g(),norm=1+.002*g(),z=truth+(active?5*rad:0)+noise,e=z-x,quality=Math.abs(norm-1)<=.03;
   // Fresh independent evidence is a synthetic input, not a detector. Unknown is false.
   let evidence=!active;
   if(arm==="iid5"&&active)evidence=w<.05;
   if(arm==="burst5"&&active)evidence=burst;
   if(arm==="missing")evidence=!active&&w>=.10;
   if(arm==="unrestricted")evidence=true;
   confirm=evidence?Math.min(3,confirm+1):0;
   let accept=false,rescue=false,prior=p,r=R;
   if(!quality)reject=0;
   else if(e*e/(p+R)<=gate){accept=true;reject=0;}
   else{
    reject=Math.min(255,reject+1);
    const allowed=arm==="unrestricted"||(arm!=="hard"&&confirm>=3);
    if(allowed&&reject>=3&&Math.abs(gyro)<=.05){
     prior=Math.max(p,(3*rad)**2);r=Math.max(R,prior*(Math.abs(e)/rad-1));accept=true;rescue=true;
    }
   }
   if(accept){const K=prior/(prior+r),dx=K*e;x+=dx;p=(1-K)**2*prior+K*K*r;if(rescue){rescues++;check(Math.abs(dx)<=rad+1e-12,"cap");if(arm!=="unrestricted")check(confirm>=3&&evidence,"evidence");}}
   // Staleness counts time since normal acceptance; rescue does not certify confidence.
   age=accept&&!rescue?0:Math.min(255,age+1);
   flag=age>=3;flagN+=+flag;
   const err=Math.abs(x-truth)*deg;
   if(err>2){lastBad=j;if(!flag)unflaggedBad++;}
   if(Math.abs(truth)*deg>2&&first===null&&err<=.5)first=t;
   if(scenario==="release"&&j>=26&&releaseRecover===null&&err<=.5)releaseRecover=t-2.5;
   if(active){activeN++;falseEvidence+=+evidence;dirtyAccept+=+accept;dirtyRescue+=+rescue;peak=Math.max(peak,err);}
   check(Number.isFinite(x)&&p>0&&Number.isFinite(p),"state");
  }
  trajectories++;return {final:Math.abs(x-truth)*deg,peak,flagN,activeN,falseEvidence,dirtyAccept,dirtyRescue,rescues,eligible:Math.abs(truth)*deg>2,first,releaseRecover,lastBad,unflaggedBad};
 }
 const sum=(a,k)=>a.reduce((s,x)=>s+x[k],0),pct=(a,p)=>a.length?a.slice().sort((x,y)=>x-y)[Math.ceil(a.length*p)-1]:null;
 for(const sd of [.03,.06])for(const scenario of scenarios)for(const arm of arms){
  const a=Array.from({length:N},(_,i)=>simulate(sd,scenario,arm,i)),eligible=a.filter(x=>x.eligible),rec=eligible.filter(x=>x.first!==null),post=a.filter(x=>x.releaseRecover!==null);
  rows.push({sd,scenario,arm,rmse:Math.sqrt(a.reduce((s,x)=>s+x.final*x.final,0)/N),p99:pct(a.map(x=>x.final),.99),peak99:pct(a.map(x=>x.peak),.99),falseEvidence:sum(a,"falseEvidence"),activeN:sum(a,"activeN"),dirtyAccept:sum(a,"dirtyAccept"),dirtyRescue:sum(a,"dirtyRescue"),dirtyRescueTrials:a.filter(x=>x.dirtyRescue>0).length,rescues:sum(a,"rescues"),recovered:rec.length,eligible:eligible.length,recoveryMedian:pct(rec.map(x=>x.first),.5),postRecovered:post.length,postMedian:pct(post.map(x=>x.releaseRecover),.5),flagFraction:sum(a,"flagN")/(N*50),unflaggedBad:sum(a,"unflaggedBad")});
 }
 check(trajectories===36*N&&propagations===trajectories*steps&&updates===trajectories*50,"accounting");
 check(rows.filter(x=>x.arm==="oracle"||x.arm==="missing").every(x=>x.dirtyRescue===0),"independent clean evidence");
 check(rows.every(x=>x.dirtyRescue<=x.dirtyAccept&&x.dirtyAccept<=x.activeN),"counts");
 return {N,trajectories,propagations,updates,checks,rows};
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
