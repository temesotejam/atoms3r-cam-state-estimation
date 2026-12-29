"use strict";
// Synthetic integer-time model, not an RTOS simulation.
function model(){
  const period=100000, n=50;let checks=0;
  function run(phase,delay,work){
    let free=0,last=-1,seen=0,ok=0,late=0,expired=0;
    // On publication or completion, an idle reader can take the newest.
    // Dispatch latency is charged before sampling latest, not before publication.
    while(true){
      let next=Math.max(last+1,0);
      if(next>=n)break;
      const t=Math.max(free,phase+next*period)+delay;
      if(t>=n*period)break;
      const k=Math.min(n-1,Math.floor((t-phase)/period));
      if(k<next)throw Error("invalid next");
      last=k;seen++;
      if(t>=(k+1)*period){expired++;free=t;continue;}
      free=t+work;
      if(free<(k+1)*period)ok++;else late++;
    }
    if(seen!==ok+late+expired||seen>n)throw Error("bad counts");
    return {ok,late,expired,unseen:n-seen};
  }
  for(let phase=0;phase<period;phase+=1000)
    for(const delay of [0,100,1000,5000,20000,50000,100000])
      for(const work of [0,100,1000,5000,20000,50000,100000,200000]){
        const a=run(phase,delay,work);checks++;
        if(delay+work<period-phase && (a.ok!==n||a.unseen))throw Error("non-overlap");
        if(work>=period&&a.ok)throw Error("impossible deadline");
      }
  // One producer, two clients. With four slots, at most three slots
  // excluded (latest + two leases) before reservation.
  let poolCases=0;
  for(let latest=0;latest<4;latest++)for(let a=-1;a<4;a++)for(let b=-1;b<4;b++){
    const free=[0,1,2,3].filter(s=>s!==latest&&s!==a&&s!==b);
    if(!free.length)throw Error("no free slot");poolCases++;
  }
  return {checks,poolCases,examples:[run(20000,1000,5000),run(95000,1000,5000),run(20000,1000,120000)]};
}
console.log(JSON.stringify(model()));
