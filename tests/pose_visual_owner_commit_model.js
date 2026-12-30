"use strict";
// Synthetic single-owner event model; no RTOS or real estimator.
function experiment(){
  function check(x,msg){if(!x)throw new Error(msg)}
  function* perm(a,p=[]){if(!a.length){yield p;return}for(let i=0;i<a.length;i++)yield* perm(a.slice(0,i).concat(a.slice(i+1)),p.concat(a[i]));}
  const modes=["stage_only_split","recheck_split","owner_commit"];
  const totals=Object.fromEntries(modes.map(m=>[m,{cases:0,commits:0,invalid:0,staleRevision:0,wrongEpoch:0,stopped:0,late:0,readerMismatch:0,finalMismatch:0,finalLostAckMismatch:0}]));
  let orders=0,oracleChecks=0;
  for(const order of perm(["S","I","V","X","R","A","Q"])){
    const idx=e=>order.indexOf(e)+1;
    if(!(idx("S")<idx("V")&&idx("V")<idx("A")))continue;
    orders++;
    for(const end of [4,6,9])for(const age of [3,5,9])for(const lost of [false,true]){
      const initialStopped=idx("X")<idx("S")&&!(idx("X")<idx("R")&&idx("R")<idx("S"));
      const between=e=>idx("S")<idx(e)&&idx(e)<idx("V");
      const oracle=!initialStopped&&idx("S")<end&&1<age&&idx("V")<end&&idx("V")-idx("S")+1<age&&!between("I")&&!between("X")&&!between("R");
      for(const mode of modes){
        const t=totals[mode];t.cases++;
        let epoch=1,rev=0,pose=0,stopped=false,watermark=0,effect=0,candidate=null,committed=false,commitEpoch=0;
        for(let i=0;i<order.length;i++){
          const now=i+1;
          switch(order[i]){
            case "S":
              if(!stopped&&now<end&&1<age)candidate={epoch,rev,pose:pose+10,stamp:now-1};
              break;
            case "I": pose+=1;rev++;break;
            case "X": stopped=true;break;
            case "R": epoch++;rev++;pose=0;stopped=false;watermark=effect=0;break;
            case "V": {
              const stale=!!candidate&&candidate.rev!==rev;
              const wrong=!!candidate&&candidate.epoch!==epoch;
              const late=!!candidate&&(now>=end||now-candidate.stamp>=age);
              const legal=!!candidate&&!stale&&!wrong&&!late&&!stopped;
              if(mode==="owner_commit"||mode==="recheck_split"){check(legal===oracle,"independent index oracle");oracleChecks++;}
              if(candidate&&(mode==="stage_only_split"||legal)){
                const before=pose;
                pose=candidate.pose;rev++;effect=1;commitEpoch=epoch;committed=true;t.commits++;
                if(!legal)t.invalid++;
                if(stale)t.staleRevision++;
                if(wrong)t.wrongEpoch++;
                if(stopped)t.stopped++;
                if(late)t.late++;
                if(mode==="owner_commit"){check(pose===before+10,"stale snapshot overwrite");watermark=1;}
              }
              break;
            }
            case "A":
              if(mode!=="owner_commit"&&!lost&&committed&&commitEpoch===epoch&&candidate.epoch===epoch)watermark=1;
              break;
            case "Q": if(watermark!==effect)t.readerMismatch++;break;
          }
          if(mode==="owner_commit")check(watermark===effect,"owner metadata/state divergence");
        }
        if(mode==="owner_commit")check(committed===oracle,"commit oracle");
        if(watermark!==effect){t.finalMismatch++;if(lost)t.finalLostAckMismatch++;}
      }
    }
  }
  check(totals.owner_commit.invalid===0&&totals.owner_commit.finalMismatch===0&&totals.owner_commit.readerMismatch===0,"owner invariant");
  check(totals.stage_only_split.invalid>0&&totals.recheck_split.finalLostAckMismatch>0,"counterexamples absent");
  return {orders,oracleChecks,totals};
}
console.log(JSON.stringify(experiment(),null,2));
