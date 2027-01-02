'use strict';
// Sequential interleaving model; no actual threads or IMU.
function run() {
  function check(b,msg){if(!b)throw Error(msg);}
  const orders=["AaBb","ABab","ABba","BAab","BAba","BbAa"];
  const patterns=[[1,1,1,1,1,1,1,1],[2,-1,3,2,-2,4,1,-1],[-3,2,1,-2,4,1,-1,2]];
  const stats={cases:0,split:{badCases:0,badCheckouts:0,badCommits:0},atomic:{badCases:0,badCheckouts:0,badCommits:0}};
  for(const events of patterns)for(let a=1;a<=4;a++)for(let b=a+1;b<=8;b++)for(const order of orders) {
    const sum=(start,end)=>events.slice(start,end).reduce((x,y)=>x+y,0);
    stats.cases++;
    for(const mode of ["split","atomic"]){
      let state=0,cursor=0,rev=0,aRev=null,B=null,bad=false;
      for(const step of order){
        if(step==="A"&&rev===0){state=sum(0,a);if(mode==="atomic")cursor=a;aRev=++rev;}
        if(step==="a"&&mode==="split"&&aRev!==null&&rev===aRev){cursor=a;++rev;}
        if(step==="B"){
          B={state,cursor,rev};
          if(B.state!==sum(0,B.cursor))stats[mode].badCheckouts++;
        }
        if(step==="b"&&B&&rev===B.rev){
          state=B.state+sum(B.cursor,b);cursor=b;++rev;
          if(state!==sum(0,cursor))stats[mode].badCommits++;
        }
        if(state!==sum(0,cursor))bad=true;
      }
      if(bad)stats[mode].badCases++;
    }
  }
  check(stats.atomic.badCases===0&&stats.atomic.badCheckouts===0&&stats.atomic.badCommits===0,"atomic continuity");
  check(stats.split.badCommits>0&&stats.split.badCheckouts>0,"split counterexample");
  const reasons=["ok","wrong_epoch","cursor_mismatch","history_lost","future_event","invalid_event","final_unavailable"];
  const diag={cases:0,unconditionalGap:0,guardedGap:0,staleGapUnconditional:0,staleGapGuarded:0};
  for(const reason of reasons)for(let mask=0;mask<16;mask++){
    const token=[1,2,3,4];const current=token.map((v,i)=>v+((mask>>i)&1));
    const isGap=reason==="history_lost"||reason==="invalid_event";
    const same=token.every((v,i)=>v===current[i]);
    const guarded=isGap&&same;
    diag.cases++;
    if(isGap)diag.unconditionalGap++;
    if(guarded)diag.guardedGap++;
    if(isGap&&mask!==0)diag.staleGapUnconditional++;
    if(guarded&&mask!==0)diag.staleGapGuarded++;
    check(guarded===(isGap&&mask===0),"gap oracle");
  }
  return {stats,diag};
}
console.log(JSON.stringify(run(), null, 2));
