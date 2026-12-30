"use strict";
// Synthetic single-worker scheduling model. All time values are integer us.
function experiment(){
  const W=100000,A=150000,G=1000,M=12000,O=8000,N=100;
  function assert(b,m){if(!b)throw Error(m)}
  function run(policy,scenario){
    let last=null,accepted=[],attempts=0,optional=0,overruns=0,stale=0,invalid=0,blocked=0,skip=0;
    for(let w=0;w<N;w++){
      const bad=w>=30&&w<40,phase=bad&&scenario==="late"?60000:20000;
      let now=w*W+phase;const end=(w+1)*W;
      const soft=!(bad&&scenario==="soft"),hard=!(bad&&scenario==="hard");
      const seq=bad&&scenario==="duplicate"?29:w;
      const capture=bad&&scenario==="stale"?now-170000:bad&&scenario==="duplicate"?29*W+15000:now-5000;
      const quality=!(bad&&scenario==="texture");
      const cost=bad&&scenario==="overrun"?90000:M;
      function mandatory(){
        if(!hard || (policy==="shared"&&!soft)){blocked++;return}
        if(last&&(seq<=last.seq||capture<=last.capture)||capture<0||capture>now||now+M+G>=end||now+M+G>=capture+A){skip++;return}
        attempts++;now+=cost;
        if(now>=end){overruns++;return}
        if(now>=capture+A){stale++;return}
        if(!quality){invalid++;return}
        last={seq,capture,finish:now};accepted.push(last);
      }
      function extras(){
        if(!hard||!soft)return;
        for(let i=0;i<4;i++){
          if(now+O+G>=end)break;
          now+=O;optional++;
        }
      }
      if(policy==="reserve"){mandatory();extras()}else{extras();mandatory()}
    }
    let freshUs=0,maxGap=0;
    for(let i=0;i<accepted.length;i++){
      const a=accepted[i],next=accepted[i+1]?.finish??N*W;
      freshUs+=Math.max(0,Math.min(next,a.capture+A)-a.finish);
      if(i)maxGap=Math.max(maxGap,a.finish-accepted[i-1].finish);
      assert(a.finish<a.capture+A,"fresh on acceptance");
      if(i)assert(a.seq>accepted[i-1].seq&&a.capture>accepted[i-1].capture,"monotonic");
    }
    assert(freshUs<=N*W,"coverage bound");
    return {accepted:accepted.length,attempts,optional,overruns,invalid,blocked,skip,stale,freshUs,maxGap};
  }
  const results={};
  for(const scenario of ["clean","late","soft","hard","texture","stale","duplicate","overrun"]){
    results[scenario]={};
    for(const policy of ["shared","separate","reserve"])results[scenario][policy]=run(policy,scenario);
  }
  assert(results.late.reserve.accepted===100&&results.late.shared.accepted===90,"late");
  assert(results.soft.reserve.accepted===100&&results.soft.shared.accepted===90,"soft");
  assert(results.hard.reserve.accepted===90&&results.texture.reserve.accepted===90,"unavoidable");
  assert(results.stale.reserve.accepted===90&&results.duplicate.reserve.accepted===90,"stale and duplicate");
  assert(results.overrun.reserve.overruns===10,"overrun counterexample");
  // Independent exhaustive one-step boundary check of strict admission and commit.
  let checks=0,admitted=0,committed=0,finishReject=0;
  for(const now of [0,1,50000,86999,87000,87001,99999,100000])
  for(const age of [0,1,100000,136999,137000,137001,149999,150000,150001])
  for(const hard of [false,true])for(const newer of [false,true])
  for(const quality of [false,true])for(const cost of [M,30000,90000]){
    const cap=now-age;
    // Here the time origin is shifted so negative relative capture is valid.
    const admit=hard&&newer&&now+M+G<W&&now+M+G<cap+A;
    const oracle=hard&&newer&&W-now>M+G&&A-age>M+G;
    assert(admit===oracle,"admission boundary");
    const commit=admit&&quality&&now+cost<W&&now+cost<cap+A;
    const oracleCommit=oracle&&quality&&cost<W-now&&cost<A-age;
    assert(commit===oracleCommit,"commit boundary");
    checks+=2;if(admit)admitted++;if(commit)committed++;
    if(admit&&!commit&&quality)finishReject++;
  }
  return {results,checks,admitted,committed,finishReject};
}
console.log(JSON.stringify(experiment(), null, 2));
