"use strict";
// #208: executable logical model; no timing or hardware claims.
function experiment(){
  // State 0 = absent (not recorded), 1 = late, 2 = reject, 3 = unknown,
  // 4 = stale, 5 = fresh. Single writer; this is a logical model, not RTOS code.
  function ledger(T,W){
    let open=0,next=0,n=[0,0,0,0,0,0],latest=null,closed=0,missing=0,late=0,writes=0,ops=0;
    function advance(target){
      if(!Number.isInteger(target)||target<open||target>W)return false;
      if(target===open)return true;
      const span=target-open, seen=n.slice(1).reduce((a,b)=>a+b,0);
      missing+=span*T-seen;late+=n[1];closed+=span;
      // Intermediate reports are deliberately not retained; cumulative counters are.
      latest=span===1?{w:open,missing:T-seen,late:n[1],reject:n[2],unknown:n[3],stale:n[4],fresh:n[5]}:
          {w:target-1,missing:T,late:0,reject:0,unknown:0,stale:0,fresh:0};
      writes++;ops++;open=target;next=open*T;n=[0,0,0,0,0,0];return true;
    }
    function record(slot,s){
      if(!Number.isInteger(slot)||!Number.isInteger(s)||slot<next||slot>=T*W||s<1||s>5)return false;
      const w=Math.floor(slot/T);
      if(!advance(w))return false;
      n[s]++;next=slot+1;
      if(next%T===0)advance(w+1);
      return true;
    }
    return {advance,record,state:()=>({open,next,latest,closed,missing,late,writes,ops})};
  }
  let checks=0,conditions=0,oldUnreported=0,newUnreported=0,fullGaps=0,maxPublications=0;
  const assert=(x,m)=>{checks++;if(!x)throw Error(m)};
  const same=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
  function oracle(w,a){const c=[0,0,0,0,0,0];for(const x of a)c[x]++;return {w,missing:c[0],late:c[1],reject:c[2],unknown:c[3],stale:c[4],fresh:c[5]}}
  for(let k=0;k<1296;k++){
    let v=k,a=[];for(let i=0;i<4;i++){a.push(v%6);v=Math.floor(v/6)}
    for(const gap of [0,1,2,7,49]){
      const W=gap+2,L=ledger(4,W);conditions++;
      for(let i=0;i<4;i++)if(a[i])assert(L.record(i,a[i]),"initial record");
      if(!a[3])oldUnreported++;
      // A close happens only after the owner has completed or abandoned in-flight work.
      assert(L.advance(1),"first explicit close");
      assert(same(L.state().latest,oracle(0,a)),"partial or full close");
      if(!L.state().latest)newUnreported++;
      const saved=L.state(),oldSlot=3;
      assert(!L.record(oldSlot,1),"old completion cannot rewrite a sealed window");
      assert(same(saved,L.state()),"rejection must not mutate");
      const target=gap+1,before=L.state().writes;
      assert(L.advance(target),"bounded gap advance");
      const after=L.state();assert(after.writes-before<=1,"bounded publication");
      if(gap){fullGaps+=gap;assert(same(after.latest,oracle(target-1,[0,0,0,0])),"latest empty window")}
      assert(after.missing===a.filter(x=>x===0).length+4*gap,"aggregate missing");
      assert(after.late===a.filter(x=>x===1).length,"aggregate late");
      assert(after.closed===target,"closed count");
      assert(L.record(target*4+1,2),"next current record");
      assert(L.advance(W),"retired owner final close");
      const end=L.state();assert(same(end.latest,oracle(target,[0,2,0,0])),"terminal partial window");
      assert(end.missing===a.filter(x=>x===0).length+4*gap+3,"final missing");
      assert(end.closed===W,"all closed");
      assert(!L.record(W*4-1,5),"post-retirement record");
      assert(!L.advance(W+1),"out of range");
      maxPublications=Math.max(maxPublications,end.writes);
    }
  }
  // Direct jump with a partial first window: its counters survive, latest report is empty.
  const J=ledger(100,50);assert(J.record(0,1),"jump initial late");assert(J.record(3,5),"jump fresh");
  const b=J.state().writes;assert(J.advance(49),"49-window jump");
  assert(J.state().writes-b===1,"one publication for 49 closed windows");
  assert(J.state().missing===4898&&J.state().late===1&&J.state().closed===49,"jump accounting");
  assert(same(J.state().latest,oracle(48,Array(100).fill(0))),"latest jump report");
  // Last-slot auto publication remains idempotent under explicit close.
  const A=ledger(2,2);assert(A.record(1,3),"auto close");
  const a=A.state();assert(A.advance(1)&&same(A.state(),a),"idempotent close");
  // A future slot advances logically only under the same single-owner completion contract.
  assert(A.record(3,1),"later slot");assert(A.state().closed===2&&A.state().late===1,"late terminal");
  return {conditions,checks,oldUnreported,newUnreported,fullGaps,maxPublications,jump:J.state(),auto:A.state()};
}
console.log(JSON.stringify(experiment(),null,2));
