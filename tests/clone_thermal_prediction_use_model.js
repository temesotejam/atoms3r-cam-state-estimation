// #185 deterministic scalar contract model; not firmware or a concurrency test.
// Run: node tests/clone_thermal_prediction_use_model.js
function experiment(){
  const assert=(ok,msg)=>{if(!ok)throw Error(msg)};
  const stats={attempts:0,issued:0,identityAccepted:0,identityUnsafe:0,readAccepted:0,readUnsafe:0,guardAccepted:0,guardUnsafe:0,rejectedState:0,rejectedFresh:0,rejectedBudget:0,physicalChecks:0,maxError:0,maxRatio:0,retainedAdvanceAccepted:0,lateRaces:0};
  const e=.2,A=30,reserve=.0001;
  const same=(a,b)=>a.owner===b.owner&&a.generation===b.generation&&a.sample===b.sample;
  const bound=(w,h)=>reserve+h*(e+.5*A*h)+Math.pow(Math.abs(w)*h,3)/12;
  for(const w of [0,3,10])
  for(const hUs of [0,1000,5000,10000])
  for(const lagUs of [0,100,1000,3000,10000])
  for(const maxAge of [5000,20000])
  for(const observedLag of [0,3000])
  for(const allowed of [.01,.03])
  for(const event of ["none","advance","replace","gap","recover","failure","restart","thermal"]){
    ++stats.attempts;
    const h=hUs*1e-6,d=lagUs*1e-6;
    const old={owner:1,generation:1,sample:100000,observed:100000-observedLag,built:100000};
    const target=old.sample+hUs, use=target+lagUs;
    const B=bound(w,h);
    if(hUs>maxAge||hUs+observedLag>maxAge||Math.abs(w)*h>.5||B>allowed)continue;
    ++stats.issued;
    const p={...old,target,B};
    // Model the serialized retained-slot contract: ordinary advance retains
    // the previous value; newer completion replaces it; barriers invalidate.
    let slot={...old}, owner=1, valid=true;
    if(event==="replace")slot={...old,sample:old.sample+1};
    if(event==="recover")slot={...old,generation:2,sample:old.sample+1};
    if(event==="restart"){owner=2;slot={...old,owner:2};}
    if(["gap","failure","thermal"].includes(event))valid=false;
    const fresh=s=>use>=s.built&&use>=s.sample&&use-s.sample<=maxAge&&use-s.observed<=maxAge;
    const identity=p.owner===owner;
    const readable=valid&&fresh(slot)&&use>=slot.sample;
    const sourceOK=identity&&readable&&same(p,slot);
    const lagBound=(Math.abs(w)+e)*d+A*(h*d+.5*d*d);
    const total=B+lagBound;
    const guard=sourceOK&&use>=p.target&&use-p.sample<=maxAge&&total<=allowed;
    // Independent scalar truth: all four extremal error/acceleration sign pairs,
    // normalized Euler quaternion angle at target vs true angle at use.
    let physicalOK=true;
    for(const signE of [-1,1])for(const signA of [-1,1]){
      const truth=(w+signE*e)*(h+d)+.5*signA*A*(h+d)**2;
      const predicted=2*Math.atan(w*h/2);
      const error=Math.abs(truth-predicted);
      ++stats.physicalChecks;
      assert(error<=total+1e-12,"lag bound violated");
      if(error>allowed+1e-12)physicalOK=false;
      if(guard){stats.maxError=Math.max(stats.maxError,error);stats.maxRatio=Math.max(stats.maxRatio,error/total);}
    }
    const unsafe=!sourceOK||!physicalOK||use-p.sample>maxAge;
    if(identity){++stats.identityAccepted;if(unsafe)++stats.identityUnsafe;}
    if(identity&&readable){++stats.readAccepted;if(unsafe)++stats.readUnsafe;}
    if(guard){++stats.guardAccepted;if(unsafe)++stats.guardUnsafe;if(event==="advance")++stats.retainedAdvanceAccepted;}
    else if(!identity||!valid||!same(p,slot))++stats.rejectedState;
    else if(!readable||use-p.sample>maxAge)++stats.rejectedFresh;
    else ++stats.rejectedBudget;
    // Explicit counterexample: invalidation can occur after any standalone
    // validation but before actuator commitment. Serialized commit must
    // validate again at the linearization point, not rely on this boolean.
    if(guard){const cachedDecision=guard;valid=false;assert(cachedDecision&&!valid,"missing race");++stats.lateRaces;}
  }
  assert(stats.guardUnsafe===0&&stats.identityUnsafe>0&&stats.readUnsafe>0&&stats.retainedAdvanceAccepted>0,"unexpected result");
  assert(stats.guardAccepted+stats.rejectedState+stats.rejectedFresh+stats.rejectedBudget===stats.issued,"count");
  return stats;
}
console.log(JSON.stringify(experiment(),null,2));
