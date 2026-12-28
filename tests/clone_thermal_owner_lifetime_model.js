"use strict";
// #180: deterministic synthetic envelope/quiescence contract; no hardware or RTOS.
function runModel(){
  const assert=(x,m)=>{checks++;if(!x)throw Error(m)};
  let checks=0, cases=0, stale=0, legitimate=0;
  const kinds=["poseCompletion","imuRecord","stopAck","gapNotice","predictionCopy"];
  // This is a deliberately abstract envelope model, not actual ingress/ACK validation.
  // localMatch represents ALL per-channel checks, including seq/age as applicable.
  const strategies=["localFields","ownerNonce","bootAndOwner"];
  const scenarios=["sameBootRecreate","newBoot","sameLifetime"];
  const counts={};
  for(const s of scenarios)counts[s]=Object.fromEntries(strategies.map(x=>[x,{old:0,valid:0,retagged:0}]));
  function accept(mode,current,packet){
    if(!packet.localMatch)return false;
    if(mode!=="localFields"&&current.owner!==packet.owner)return false;
    if(mode==="bootAndOwner"&&current.boot!==packet.boot)return false;
    return true;
  }
  for(const scenario of scenarios)for(const kind of kinds)
  for(const epoch of [1n,3n,4294967297n])for(const sample of [1n,10000n,4294967297n])
  for(const localMatch of [false,true])for(const mode of strategies){
    const old={boot:1n,owner:1n,epoch,revision:1n,generation:1n,sample,kind,localMatch};
    const current={...old,boot:scenario==="newBoot"?2n:1n,owner:scenario==="sameBootRecreate"?2n:1n};
    const fresh={...current};
    const staleResult=accept(mode,current,old);
    const expected=localMatch&&(scenario==="sameLifetime"||mode==="localFields"||(scenario==="newBoot"&&mode==="ownerNonce"));
    assert(staleResult===expected,"old envelope");
    assert(accept(mode,current,fresh)===localMatch,"fresh envelope");
    // Re-stamping a delayed payload launders provenance. None of the strategies can detect it.
    const retagged={...old,boot:current.boot,owner:current.owner};
    assert(accept(mode,current,retagged)===localMatch,"retagging counterexample");
    cases++;
    if(staleResult)counts[scenario][mode].old++;
    if(accept(mode,current,fresh))counts[scenario][mode].valid++;
    if(accept(mode,current,retagged))counts[scenario][mode].retagged++;
    if(scenario!=="sameLifetime"&&staleResult)stale++;
    if(localMatch)legitimate++;
  }
  // Nonce proves identity, not quiescence. Six independent prerequisites,
  // with fail-closed reset and no timeout-as-ACK substitution.
  const prereqs=["closed","producerParked","matchingWorkerAck","fifoEmpty","leasesReleased","noInFlightCallbacks"];
  let gates=0,unsafeNonceOnly=0,ready=0,unsafeGuard=0;
  for(let mask=0;mask<64;mask++)for(const timeout of [false,true]){
    const state=Object.fromEntries(prereqs.map((k,i)=>[k,Boolean(mask&(1<<i))]));
    const safe=prereqs.every(k=>state[k]);
    const guard=state.closed&&state.producerParked&&state.matchingWorkerAck&&state.fifoEmpty&&state.leasesReleased&&state.noInFlightCallbacks;
    assert(guard===safe,"quiescence");
    if(guard)ready++;
    if(!safe)unsafeNonceOnly++; // identity-only policy always permits reset
    if(guard&&!safe)unsafeGuard++;
    if(timeout&&!safe)assert(!guard,"timeout not retirement");
    gates++;
  }
  const max=(1n<<64n)-1n;
  const next=n=>n===max?null:n+1n;
  assert(next(0n)===1n&&next(max-1n)===max&&next(max)===null,"owner counter exhaustion");
  return {cases,checks,stale,legitimate,counts,gates,ready,unsafeNonceOnly,unsafeGuard};
}
console.log(JSON.stringify(runModel(),null,2));
