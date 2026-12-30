// Synthetic sequentially-consistent interleavings, not RTOS or image accuracy.
// node tests/pose_visual_group_stop_model.js
function experiment() {
  const threads=[["aBegin","aRelease","aCommit"],["bBegin","bRelease","bCommit"],
    ["stopA","stopB","ack"],["snapshot","use"]];
  const assert=(ok,msg)=>{if(!ok)throw Error(msg);};
  function enumerate(fn) {
    const pos=[0,0,0,0], order=[];
    function walk(){if(order.length===11){fn(order);return;}
      for(let i=0;i<4;i++)if(pos[i]<threads[i].length){
        order.push(threads[i][pos[i]++]);walk();--pos[i];order.pop();
      }}
    walk();
  }
  // Stop is terminal; one in-flight worker per channel, no restart.
  // Release denotes return of the entire lease; commit is a later metadata step.
  // Each event advances a synthetic integer clock. Capture stamp = 0.
  function simulate(order, shared, recheck, same, age, deadline) {
    const state=[0,1].map(i=>({stopped:false,busy:false,leased:false,result:false,seq:i===0||same?1:2}));
    let copied=false, used=false, badUse=false, latePublish=0, earlyAck=false, ack=false;
    let globalStop=false;
    for(let k=0;k<order.length;k++){
      const now=k+1,e=order[k], eligible=now<age&&now<deadline;
      if(e==="stopA"){
        globalStop=true;
        for(const i of shared?[0,1]:[0]){state[i].stopped=true;state[i].result=false;}
      }else if(e==="stopB"){
        state[1].stopped=true;state[1].result=false;
      }else if(e==="ack"){
        ack=state.every(s=>s.stopped&&!s.busy);
        earlyAck=ack&&state.some(s=>s.leased||s.busy);
      }else if(e==="snapshot"){
        // Optimistically grant an atomic paired snapshot even to the baseline.
        copied=state.every(s=>s.result)&&same&&eligible;
      }else if(e==="use"){
        used=copied&&(!recheck||(!globalStop&&eligible&&state.every(s=>s.result)));
        badUse=used&&(globalStop||!eligible||!state.every(s=>s.result)||!same);
      }else{
        const s=state[e[0]==="a"?0:1];
        if(e.endsWith("Begin")){
          if(!s.stopped&&eligible){s.busy=true;s.leased=true;}
        }else if(e.endsWith("Release")){
          if(s.busy)s.leased=false;
        }else if(e.endsWith("Commit")){
          if(s.busy){
            assert(!s.leased,"commit before release");
            if(!s.stopped&&eligible){s.result=true;if(globalStop)latePublish++;}
            s.busy=false;
          }
        }
      }
      assert(!state.some(s=>s.leased&&!s.busy),"lease without owner");
    }
    assert(!state.some(s=>s.busy||s.leased),"undrained fixture");
    return {used,badUse,latePublish,earlyAck,ack};
  }
  const rows=[];
  for(const same of [true,false])for(const age of [8,20])for(const deadline of [9,20]){
    const row={same,age,deadline,n:0,independentLate:0,independentBadUse:0,sharedCopyBadUse:0,
      sharedStrictBadUse:0,strictUse:0,strictAck:0,oracleMismatch:0};
    enumerate(order=>{
      const a=simulate(order,false,false,same,age,deadline);
      const b=simulate(order,true,false,same,age,deadline);
      const c=simulate(order,true,true,same,age,deadline);
      const t=e=>order.indexOf(e)+1;
      const limit=Math.min(t("stopA"),age,deadline);
      // Independent position-only oracle for shared terminal stop and paired use.
      const expectedUse=same&&t("aCommit")<t("snapshot")&&t("bCommit")<t("snapshot")&&t("use")<limit;
      const expectedAck=["a","b"].every(p=>t(p+"Begin")>=limit||t(p+"Commit")<t("ack"));
      row.n++;row.independentLate+=a.latePublish;
      row.independentBadUse+=Number(a.badUse);row.sharedCopyBadUse+=Number(b.badUse);
      row.sharedStrictBadUse+=Number(c.badUse);row.strictUse+=Number(c.used);row.strictAck+=Number(c.ack);
      row.oracleMismatch+=Number(c.used!==expectedUse||c.ack!==expectedAck);
      assert(!a.earlyAck&&!b.earlyAck&&!c.earlyAck,"early all-channel ACK");
      assert(!b.latePublish&&!c.latePublish,"shared post-stop publish");
      assert(!c.badUse,"strict stale use");
    });
    assert(row.n===92400&&row.oracleMismatch===0,"enumeration/oracle");
    rows.push(row);
  }
  // Reusable generation check: old copies cannot be reauthorized by a new
  // generation, even when sequence and timestamps happen to match.
  let epochCases=0,epochReject=0;
  for(const current of [1,2,3])for(const a of [1,2,3])for(const b of [1,2,3])
    for(const seqA of [1,2])for(const seqB of [1,2])for(const stopped of [false,true]){
      const accept=!stopped&&a===current&&b===current&&seqA===seqB;
      const oracle=(!stopped&&new Set([current,a,b]).size===1&&seqA-seqB===0);
      assert(accept===oracle,"epoch mismatch");epochCases++;epochReject+=Number(!accept);
    }
  return {rows,epochCases,epochReject};
}
if(typeof module!=="undefined")module.exports=experiment;
if(typeof require!=="undefined"&&require.main===module)console.log(JSON.stringify(experiment(),null,2));
