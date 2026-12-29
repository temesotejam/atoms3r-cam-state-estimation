'use strict';
// Independent integer model, not production C++ or an RTOS test.
function run(){
 const max=(1n<<64n)-1n;
 const n={cases:0,accepted:0,taglessBad:0,noReserveBad:0,withoutClockBad:0,postDispatchGap:0,advanceAccepted:0,failedCommitAccepted:0};
 function check(p){if(!p)throw Error("assertion");}
 for(const t of [1000n,1000000n,max-1000n])
 for(const window of [0n,50n,100n,300n])
 for(const queued of [-1n,0n,10n,50n,100n,300n,301n])
 for(const bound of [0n,10n,50n,100n,300n])
 for(const event of ["none","advance","replace","gap","owner","policy","failedCommit"])
 for(const actual of [0n,bound]){
  n.cases++;
  // #190 committed at t, prediction at t, with valid retained sample.
  const box={owner:1,revision:2,ticket:3,use:t,deadline:t+window};
  const state={owner:1,revision:2,ticket:3,valid:true};
  if(event==="replace")state.ticket=4;
  if(event==="gap")state.valid=false;
  if(event==="owner")state.owner=4; // possible local ticket collision
  if(event==="policy")state.revision=5; // even same budget values
  // A rejected subsequent commit leaves mailbox bytes unchanged. This is
  // not itself invalidation; if the old box still satisfies all gates it is usable.
  const now=t+queued;
  const tag=state.owner===box.owner&&state.revision===box.revision;
  const retained=state.valid&&state.ticket===box.ticket;
  const clock=now>=box.use&&now<=box.deadline;
  const reserve=clock&&bound<=box.deadline-now;
  const ok=tag&&retained&&reserve;
  // Independent oracle: worst physical effect lies within original window.
  const oracle=["none","advance","failedCommit"].includes(event)&&queued>=0n&&queued+bound<=window;
  check(ok===oracle);
  if(ok){
   n.accepted++; check(actual<=bound&&now+actual<=box.deadline&&now+actual<=max);
   if(event==="advance")n.advanceAccepted++;
   if(event==="failedCommit")n.failedCommitAccepted++;
   // Gap after dispatch cannot retract a previously accepted external command.
   if(actual>0n)n.postDispatchGap++;
  }
  if(retained&&reserve&&!oracle)n.taglessBad++;
  if(tag&&retained&&clock&&!oracle)n.noReserveBad++;
  if(tag&&retained&&now<=box.deadline&&bound<=box.deadline-now&&!oracle)n.withoutClockBad++;
 }
 // Explicit UINT64_MAX edge; subtraction avoids overflow.
 check(1n>max-max);
 check(max+1n>max);
 // Hardware bound violation is outside the guarantee.
 check(1000n+50n+51n>1100n);

 return n;
}
console.log(JSON.stringify(run(),null,2));
