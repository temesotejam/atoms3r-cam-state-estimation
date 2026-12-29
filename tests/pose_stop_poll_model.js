// #212: deterministic synthetic stop-poll model; no hardware measurement.
function experiment() {
  const check=(b)=>{if(!b)throw Error("invariant");};
  const rows=[]; let count=0, extraCases=0, blackout=0;
  // Stop just before or after any event on a 25us grid.
  // One owner, no reentry; all work ends before next slot.
  for(const T of [2500,1000]) for(const K of [1,2,4,10]) {
    let maxExtra=0,maxWait=0,n=0,sumExtra=0;
    for(let t=0;t<K*T;t+=25) for(const after of [false,true]) {
      const stopped=(s)=>s>t||(s===t&&!after);
      let extra=0, detected=-1;
      for(let i=0;i<=K;i++){
        const s=i*T;
        if(i%K===0 && stopped(s)){detected=s;break;}
        if(stopped(s))extra++;
      }
      const expectedFirst=after?Math.floor(t/T)+1:Math.ceil(t/T);
      const expectedPoll=after?Math.floor(t/(K*T))+1:Math.ceil(t/(K*T));
      check(detected===expectedPoll*K*T);
      check(extra===expectedPoll*K-expectedFirst);
      check(extra>=0&&extra<=K-1);
      check(detected-t>=0&&detected-t<=K*T);
      if(K===1)check(extra===0);
      maxExtra=Math.max(maxExtra,extra);maxWait=Math.max(maxWait,detected-t);
      sumExtra+=extra;extraCases+=Number(extra>0);n++;count++;
    }
    rows.push({T,K,n,maxExtra,maxWait,meanExtra:sumExtra/n});
    // A scheduled poll cannot run during blackout. Time bound is conditional.
    for(const gap of [1,5,20]) {
      const stop=1, resumed=K*T+gap*100000;
      check(resumed-stop>K*T);blackout++;
    }
  }
  return {count,extraCases,blackout,rows};
}
console.log(JSON.stringify(experiment()));
