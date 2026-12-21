'use strict';
// Abstract schedule model, not target timing or a physical camera simulation.
function experiment() {
  let checks=0;
  function check(v,msg){++checks;if(!v)throw Error(msg);}
  // Idealized periodic source: no queue, latest frame only. Times in us.
  // At each source opportunity the sequential producer can be blocked by consumers.
  // Independent readers have separate abstract execution resources, not ESP scheduling.
  function simulate(independent,minPair,work,frames=300) {
    const period=33333, delay=20000, otherWork=2000, limit=50000;
    let producerFree=0, visionFree=0, otherFree=0, lastRef=0;
    let published=0, other=0, otherFresh=0, accepted=0, seed=0, skipped=0, expired=0, busy=0, dropped=0, maxOtherAge=0, maxHold=0;
    for(let i=1;i<=frames;i++){
      const stamp=i*period, t=stamp+delay;
      if(t<producerFree){dropped++;continue;}
      published++;
      let end=t;
      if(t<visionFree){busy++;}
      else if(lastRef&&stamp-lastRef<minPair){skipped++;}
      else{
        const pair=lastRef&&stamp-lastRef<=140000;
        visionFree=t+work; end=visionFree;
        maxHold=Math.max(maxHold,work);
        if(visionFree-stamp>limit){expired++;lastRef=0;}
        else {if(pair)accepted++;else seed++;lastRef=stamp;}
      }
      const otherStart=independent?t:end;
      if(otherStart>=otherFree){
        other++;otherFree=otherStart+otherWork;
        const age=otherFree-stamp;
        if(age<=limit)otherFresh++;
        maxOtherAge=Math.max(maxOtherAge,age);
      }
      producerFree=independent?t:Math.max(end,otherFree);
    }
    check(published+dropped===frames,"producer accounting");
    check(accepted+seed+skipped+expired+busy===published,"vision accounting");
    check(otherFresh<=other&&other<=published,"other accounting");
    return {published,dropped,other,otherFresh,accepted,seed,skipped,expired,busy,maxOtherAge,maxHold};
  }
  const rows=[];
  for(const min of [0,90000])for(const work of [3000,15000,40000,80000]){
    const seq=simulate(false,min,work),ind=simulate(true,min,work);
    check(ind.published===300&&ind.otherFresh===300,"ideal independent producer");
    check(seq.published<=ind.published,"producer monotonic");
    if(work>30000)check(ind.accepted===0&&seq.accepted===0,"deadline");
    rows.push({min,work,seq,ind});
  }
  check(rows[0].seq.accepted===299,"nominal 30Hz");
  check(rows[4].ind.accepted===99,"nominal 10Hz");
  // Epoch interleavings: a mailbox publish and consume both require current epoch.
  // Reset at each boundary; checks are logical serialization, not real mutex tests.
  const races=[];
  for(let resetAt=0;resetAt<=4;resetAt++){
    let epoch=1, observed=0, mailbox=0, used=false;
    for(let step=0;step<4;step++){
      if(step===resetAt)epoch=2;
      if(step===0)observed=epoch;
      if(step===1){/* image work outside locks */}
      if(step===2&&observed===epoch)mailbox=observed;
      if(step===3&&mailbox===epoch)used=true;
    }
    check(used===(resetAt===0||resetAt===4),"epoch race");
    races.push({resetAt,used});
  }
  return {checks,rows,races};
}
console.log(JSON.stringify(experiment(),null,2));
