// Synthetic single-owner contract experiment; not firmware or sensor validation.
function experiment(){
  const check=(ok,msg)=>{if(!ok)throw Error(msg)};
  const counts={cases:0,healthy:0,ringLoss:0,sourceGap:0,overwrite:0,wrongKey:0,wrongCut:0,strictAccepted:0,strictMismatch:0,timeOnlyBad:0,ringEndBad:0,unboundBad:0,hiddenGapAccepted:0};
  // One owner. Complete acquisition batch at t=0 seeds gravity/bias and last gyro.
  // Synthetic event IDs are only an oracle, not real sensor counters.
  for(const cap of [4,8,16,32])
  for(let n=0;n<=36;n++)
  for(let equal=0;equal<=1;equal++)
  for(const fault of ["none","middle","last","sourceReported","sourceSilent"])
  for(const token of ["correct","wrongKey","wrongCut"]){
    if(n===0&&fault!=="none")continue;
    if(n<2&&fault==="middle")continue;
    // Two consumed events: gyro and accel; no other event is in the seed.
    const seed={epoch:7,key:11,next:102,t:0};
    let owner=seed.next, ringNext=seed.next, poisoned=false, sourceReported=false;
    const all=Array.from({length:n},(_,i)=>({seq:102+i,t:equal?Math.floor(i/2):i+1}));
    let stored=[];
    const missing=fault==="middle"?Math.floor(n/2)-1:n-1;
    for(let i=0;i<n;i++){
      if((fault==="sourceReported"||fault==="sourceSilent")&&i===missing){
        if(fault==="sourceReported")sourceReported=true;
        continue; // no sequence can be assigned to an unseen sample
      }
      const event={id:all[i].seq,seq:owner++,t:all[i].t};
      if((fault==="middle"||fault==="last")&&i===missing)continue;
      if(event.seq!==ringNext){poisoned=true;continue}
      ringNext++;
      stored.push(event);if(stored.length>cap)stored.shift();
    }
    const oldest=ringNext-stored.length;
    const candidate={...seed,key:token==="wrongKey"?12:11,next:token==="wrongCut"?103:102};
    const bound=candidate.epoch===seed.epoch&&candidate.key===seed.key&&candidate.next===seed.next;
    const strict=bound&&!sourceReported&&!poisoned&&owner===ringNext&&candidate.next>=oldest&&candidate.next<=owner;
    // Strict oracle uses actually delivered source events; sourceSilent is unknowable.
    const observableOk=token==="correct"&&(fault==="none"||fault==="sourceSilent")&&n-(fault==="sourceSilent"?1:0)<=cap;
    counts.cases++;if(strict!==observableOk)counts.strictMismatch++;
    if(strict)counts.strictAccepted++;
    if(token==="wrongKey")counts.wrongKey++;
    if(token==="wrongCut")counts.wrongCut++;
    if(fault==="sourceReported")counts.sourceGap++;
    if(fault==="middle"||fault==="last")counts.ringLoss++;
    if(fault==="none"&&n>cap)counts.overwrite++;
    if(fault==="none"&&token==="correct"&&n<=cap){
      counts.healthy++;
      const expected=all.map(e=>e.seq);
      check(JSON.stringify(stored.map(e=>e.id))===JSON.stringify(expected),"healthy sequence");
      if(JSON.stringify(stored.filter(e=>e.t>seed.t).map(e=>e.id))!==JSON.stringify(expected))counts.timeOnlyBad++;
    }
    // Compare substituting ring cursor for independent owner cursor.
    if(token==="correct"&&fault==="last"&&!poisoned&&seed.next>=oldest&&seed.next<=ringNext)counts.ringEndBad++;
    // Compare trusting a separately supplied key/cut without seed binding.
    if(fault==="none"&&token!=="correct"&&candidate.next>=oldest&&candidate.next<=ringNext)counts.unboundBad++;
    if(strict&&fault==="sourceSilent")counts.hiddenGapAccepted++;
  }
  check(counts.strictMismatch===0,"strict versus observable oracle");
  check(counts.timeOnlyBad>0&&counts.ringEndBad>0&&counts.unboundBad>0&&counts.hiddenGapAccepted>0,"counterexamples");
  return counts;
}
console.log(JSON.stringify(experiment(),null,2));
