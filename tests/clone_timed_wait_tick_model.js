// Ideal tick model; not a FreeRTOS execution. Run with node.
function tickModel(){
 let cases=0, waits=0, early=0, maxLate={};
 for(const hz of [100,250,1000]) for(const interval of [500,1000,2000,5000]){
  const tick=1000000/hz; let late=0, maxWait=0;
  for(let phase=0;phase<tick;phase++){
   let now=100*tick+phase, pendingBits=1, sends=1;
   for(let fail=0;fail<2;fail++){
    const due=now+interval;let n=0;
    while(now<due){
     const ticks=Math.min(2,Math.ceil((due-now)/tick));
     if(ticks<1)throw Error("zero tick");
     now=(Math.floor(now/tick)+ticks)*tick;
     ++n;++waits;
     if(now<due)++early;
     if(n>32)throw Error("no progress");
    }
    if(now<due||pendingBits!==1)throw Error("early send or lost bit");
    late=Math.max(late,now-due);maxWait=Math.max(maxWait,n);
    ++sends;now+=37; // synthetic send cost
   }
   pendingBits|=2;const seen=pendingBits;pendingBits=0;
   if(sends!==3||seen!==3||pendingBits!==0)throw Error("bad drain");
   ++cases;
  }
  maxLate[`${hz}Hz/${interval}us`]={maxLateUs:late,maxWait};
 }
 return {cases,waits,early,maxLate};
}
console.log(JSON.stringify(tickModel(),null,2));
