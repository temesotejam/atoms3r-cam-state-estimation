'use strict';
// Independent deterministic event model, not the firmware implementation.
function experiment(){
  let checks=0, cases=0, reads=0, late=0, faultReads=0;
  function check(x){++checks;if(!x)throw Error("assertion "+checks);}
  const rows=[];
  for(const T of [2500,5000])for(const D of [0,250,750,1500,2400,2600,4900,5100])for(const A of [2500,5000,10000])for(const mode of ["normal","gap","thermal","failure"]){
    let strict=0,held=0,total=0, maxAge=0;
    for(let phase=0;phase<1000;phase+=100){
      ++cases;
      let generation=1, sample=0, good=true, current=null, old=null, consumed=false;
      let events=[];
      for(let s=0;s<210000;s+=T){events.push([s,1,s],[s+D,2,s]);}
      if(mode==="gap"||mode==="thermal")events.push([150000,0,0],[175000,0,1]);
      for(let t=100000+phase;t<200000;t+=1000)events.push([t,3,0]);
      events.sort((a,b)=>a[0]-b[0]||a[1]-b[1]);
      let pending=new Map();
      for(const [t,type,s] of events){
        if(type===0){++generation;good=!!s;current=old=null;consumed=false;continue;}
        if(type===1){sample=s;current=null;consumed=false;pending.set(s,generation);continue;}
        if(type===2){
          const g=pending.get(s);pending.delete(s);
          if(s!==sample||g!==generation||consumed){++late;continue;}
          consumed=true;
          const fail=mode==="failure"&&s===150000;
          if(fail||!good){current=old=null;continue;}
          current=old={s,g};continue;
        }
        ++reads;++total;
        const valid=p=>p!==null&&good&&p.g===generation&&p.s<=t&&t-p.s<=A;
        const v=valid(current),h=valid(old);
        check(!v||h);
        if(v){++strict;check(current.s===sample);}
        if(h){++held;maxAge=Math.max(maxAge,t-old.s);check(old.s<=sample&&t-old.s<=A);}
        if(mode==="normal"){
          const latest=Math.floor(t/T)*T;
          const latestDone=Math.floor((t-D)/T)*T;
          check(v===(D<T&&latest===latestDone&&t-latest<=A));
          check(h===(D<T&&t-latestDone<=A));
        }
        if((mode==="gap"||mode==="thermal")&&t>=150000&&t<175000){++faultReads;check(!v&&!h);}
        if(mode==="failure"&&D<T&&t>=150000+D&&t<150000+T+D){++faultReads;check(!v&&!h);}
      }
    }
    rows.push({T,D,A,mode,total,strict,held,maxAge});
  }
  // Additional contract counterexample: copied value is not revocable by the mailbox.
  // A reader may still hold a pre-gap value after invalidation; recheck is not a lease.
  return {cases,reads,checks,late,faultReads,rows};
}
const r=experiment(); console.log(JSON.stringify(r,null,2));
