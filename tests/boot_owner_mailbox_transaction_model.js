"use strict";
function run(){
  // Abstract owner/mailbox model, not actual estimator code. Times in us.
  const counts={cases:0,eligible:0,guardedMismatch:0,guardedRejectedMutated:0,liveFirstMismatch:0,mailboxFirstWrongAccept:0,equalTimeStaleAccepted:0,retryAccepted:0};
  const assert=(x,m)=>{if(!x)throw Error(m)};
  for(const change of ["none","sameTime","newer","invalidate","cancel","gap","reset","newPermit","ingressOnly"])
  for(const stamp of [999,1000,1001,1011])
  for(const wait of [-1,0,1,5,10,11,20])
  for(const tail of [0,1,5,10])
  for(const remaining of [0,1,5,10,20])
  for(const initialValid of [false,true]){
    const entry=1010, now=entry+wait, end=entry+remaining;
    const prepared={epoch:1,key:1,revision:5,stamp,origin:2};
    let s={epoch:1,key:1,revision:5,mark:1000,live:1,pub:initialValid?1:0,pending:true};
    switch(change){
      case "sameTime":s.revision++;s.live=s.pub=3;break;
      case "newer":s.revision++;s.mark=1001;s.live=s.pub=3;break;
      case "invalidate":s.revision++;s.pub=0;break;
      case "cancel":case "gap":s.pending=false;break;
      case "reset":s={epoch:2,key:1,revision:0,mark:0,live:0,pub:0,pending:false};break;
      case "newPermit":s.key=2;s.pending=true;break;
      case "ingressOnly":s.revision++;break;
    }
    const before={...s};
    // Deadline is deliberately grant-limited here; start/ready bounds tested in #285.
    const mailboxOK=now>=entry && now<=end && tail<=end-now &&
      prepared.epoch===s.epoch && stamp>=s.mark && stamp<=now && stamp!==0;
    const keyOK=s.pending&&s.epoch===prepared.epoch&&s.key===prepared.key;
    const revisionOK=s.revision===prepared.revision;
    const accepted=mailboxOK&&keyOK&&revisionOK;
    // Independent oracle expressed as event trace: only an unmodified transaction can
    // commit; inclusive completion deadline and visible timestamp bounds apply.
    const expected=change==="none" && wait>=0 && wait+tail<=remaining &&
      stamp>=1000 && stamp<=1010+wait;
    counts.cases++;
    if(expected)counts.eligible++;
    if(accepted!==expected)counts.guardedMismatch++;
    // Contrast A: naïve live assignment first, then mailbox (even with key/revision gates).
    const splitLive=keyOK&&revisionOK?2:s.live;
    const splitPub=accepted?2:s.pub;
    if(!accepted&&(splitLive!==s.live||splitPub!==s.pub))counts.liveFirstMismatch++;
    // Contrast B: only mailbox timestamp/epoch/deadline; ignores owner transaction.
    if(mailboxOK&&!expected){
      counts.mailboxFirstWrongAccept++;
      if(change==="sameTime"&&stamp===1000)counts.equalTimeStaleAccepted++;
    }
    // Proposed owner transaction: consume matching attempt once, no state mutation on rejection.
    if(keyOK)s.pending=false;
    if(accepted){s.live=s.pub=2;s.mark=stamp;s.revision++;}
    if(!accepted&&(s.live!==before.live||s.pub!==before.pub||s.mark!==before.mark||s.revision!==before.revision))counts.guardedRejectedMutated++;
    const retry=s.pending&&s.epoch===prepared.epoch&&s.key===prepared.key&&s.revision===prepared.revision&&mailboxOK;
    if(retry)counts.retryAccepted++;
    assert(!accepted||(s.live===s.pub&&s.mark===stamp),"commit mismatch");
    assert(change!=="newPermit"||s.pending,"old candidate consumed new key");
  }
  assert(counts.guardedMismatch===0&&counts.guardedRejectedMutated===0&&counts.retryAccepted===0,"guard failed");
  assert(counts.liveFirstMismatch>0&&counts.equalTimeStaleAccepted>0,"missing counterexample");
  return counts;
}
console.log(JSON.stringify(run(), null, 2));
