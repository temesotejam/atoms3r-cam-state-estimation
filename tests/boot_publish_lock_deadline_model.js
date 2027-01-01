"use strict";
// Synthetic timing contract; no real lock or target benchmark.
function run(assert) {
  let cases=0, unsafe=0, boundedPreUnsafe=0, guardedUnsafe=0, accepted=0, refused=0, missed=0, overrun=0, overrunAccepted=0, checks=0, boundedCases=0, boundedAccepted=0;
  function check(x){checks++;assert(x);}
  // Integer microseconds relative to an arbitrary clock; inclusive deadline.
  for(const remaining of [0,1,5,10,20,50,100])
  for(const wait of [0,1,5,10,20,50,100,200])
  for(const tail of [0,1,5,10,20])
  for(const actual of [0,1,5,10,20,50])
  for(const stamp of [98,99,100,101,102])
  for(const epoch of [6,7,8]){
    ++cases;
    const mark=100, now=1000, deadline=now+remaining, acquired=now+wait;
    const valid=epoch===7&&stamp>=mark;
    const pre=valid&&tail<=remaining;
    const post=valid&&acquired<=deadline&&tail<=deadline-acquired;
    const completed=acquired+actual;
    if(actual<=tail){boundedCases++;if(pre&&completed>deadline)boundedPreUnsafe++;if(post)boundedAccepted++;}
    if(pre&&completed>deadline)unsafe++;
    if(post){accepted++;if(completed>deadline){overrun++;if(actual<=tail)guardedUnsafe++;}if(actual>tail)overrunAccepted++;}
    else {refused++;if(valid&&completed<=deadline)missed++;}
    // A value-copy under the same lock, not a threaded C++ test.
    const before={epoch:7,stamp:mark,origin:1,q:10};
    const value=post?{epoch,stamp,origin:2,q:20}:before;
    check(value.epoch===7&&value.stamp>=mark);
    check((value.origin===2)===(value.q===20));
    if(!post)check(value===before);
    if(post&&actual<=tail)check(completed<=deadline);
    check(!post||pre);
  }
  // Explicit reset: epoch must increase; reject stale ordinary output after
  // reset, even when its sample timestamp is greater than the new watermark.
  let resetCases=0, staleRejected=0;
  for(const oldEpoch of [1,2,7])
  for(const newEpoch of [oldEpoch,oldEpoch+1,oldEpoch+2])
  for(const incomingEpoch of [oldEpoch,oldEpoch+1,oldEpoch+2])
  for(const stamp of [0,1,99,100,101]){
    resetCases++;
    const reset=newEpoch>oldEpoch;
    const active=reset?newEpoch:oldEpoch, watermark=reset?0:100;
    const ok=incomingEpoch===active&&stamp>=watermark&&stamp!==0;
    if(reset&&incomingEpoch===oldEpoch){check(!ok);staleRejected++;}
    if(!reset)check(!ok||stamp>=100);
    check(!ok||incomingEpoch===active);
  }
  check(guardedUnsafe===0);check(boundedPreUnsafe>0);check(overrun>0);
  return {cases,boundedCases,boundedAccepted,boundedPreUnsafe,unsafe,guardedUnsafe,accepted,refused,missed,overrun,overrunAccepted,resetCases,staleRejected,checks};
}
console.log(JSON.stringify(run(require("node:assert/strict").ok)));
