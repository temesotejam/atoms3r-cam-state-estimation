'use strict';
// Synthetic serial publication worker. Canonical IMU propagation is independent.
function experiment(){
 let checks=0,cases=0,reads=0,blocked=0,oldRejected=0;
 const ck=x=>{++checks;if(!x)throw Error("check "+checks)};
 const rows=[];
 for(const T of [2500,5000])for(const C of [500,1500,2600,5100,12000])for(const P of [0,5000,10000])for(const A of [5000,10000])for(const mode of ["normal","gap","rebase"])for(const policy of ["latest","completed"]){
  let n=0,valid=0,ageMax=0,starts=0,finishes=0,busy=0,skips=0;
  for(let phase=0;phase<1000;phase+=100){
   ++cases;
   let gen=1,good=true,last=null,job=null,out=null,next=0,launched=0,angle=0,integrated=0,prevAccepted=0;
   for(let t=0;t<500000;t+=100){
    const measured=t>=100000;
    if(mode!=="normal"&&(t===250000||t===300000)){
      ++gen;good=t===300000;out=null;last=null;prevAccepted=0;
    }
    if(t%T===0){if(t){angle+=100*T/1e6;integrated++;}
      last={s:t,g:gen,q:angle,good};}
    if(job&&job.end===t){
      if(job.g!==gen||!good){++oldRejected;}
      else if(policy==="completed"||job.s===last.s){
        ck(job.s>=prevAccepted&&job.s<=last.s);prevAccepted=job.s;
        out={s:job.s,g:job.g,q:job.q};if(measured)++finishes;
      }
      job=null;
    }
    if(good&&!job&&last&&last.s!==launched&&t>=next){
      job={...last,end:t+C};launched=last.s;next=t+P;if(measured)++starts;
    }else if(good&&last&&t%T===0&&last.s!==launched&&measured)++skips;
    if(measured&&job)busy+=100;
    if(measured&&t%1000===phase){
      ++n;++reads;
      const ok=out&&good&&out.g===gen&&t>=out.s&&t-out.s<=A;
      if(!good){++blocked;ck(!ok);}
      if(ok){++valid;ageMax=Math.max(ageMax,t-out.s);ck(Math.abs(out.q-100*out.s/1e6)<1e-8);ck(out.s<=last.s);}
    }
   }
   ck(integrated===Math.floor(499900/T));ck(Math.abs(angle-integrated*100*T/1e6)<1e-8);
  }
  rows.push({T,C,P,A,mode,policy,n,valid,ageMax,starts,finishes,busy,skips});
 }
 return {cases,reads,checks,blocked,oldRejected,rows};
}
console.log(JSON.stringify(experiment(),null,2));
