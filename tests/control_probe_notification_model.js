// Research 052: deterministic notification/phase model; no hardware timing.
function run(){
 const P=1000,N=1000,H=N*P;let checks=0;
 function check(x){if(!x)throw Error("check "+checks);checks++;}
 function model(arrivals,work){
  const a=arrivals.slice().sort((x,y)=>x-y);let i=0,next=0,free=0,done=0,miss=0,skip=0,coalesced=0,stale=0,max=0;
  while(i<a.length){
   const start=Math.max(free,a[i]);if(start>=H)break;
   let n=0;while(i<a.length&&a[i]<=start){i++;n++;}
   coalesced+=n-1;
   const slot=Math.floor(start/P);
   if(slot<next){stale++;continue;}
   skip+=slot-next;next=slot+1;
   free=start+work(slot);const response=free-slot*P;max=Math.max(max,response);
   if(response<=P)done++;else miss++;
  }
  skip+=N-next;check(done+miss+skip===N);
  return {done,miss,skip,coalesced,stale,max};
 }
 const regular=Array.from({length:N},(_,i)=>i*P+40);
 const nominal=model(regular,()=>100);
 const phase=model(regular.map((_,i)=>i*P+950),()=>100);
 const burst=model(regular.map((x,i)=>i>=100&&i<104?regular[104]:x),()=>100);
 const stall=model(regular,i=>i===200?3300:100);
 check(nominal.done===1000&&nominal.max===140);
 check(phase.miss===1000&&phase.max===1050);
 check(burst.skip===4&&burst.done===996&&burst.coalesced===4);
 check(stall.skip===2&&stall.miss===1&&stall.done===997&&stall.max===3340);
 // Timer epoch lies in [lo,hi]. Check only the known slot.
 function classify(lo,hi,start,end){
   if(start<hi)return "ambiguous-release";
   const a=Math.floor((start-lo)/P),b=Math.floor((start-hi)/P);
   if(a!==b)return "ambiguous-release";
   if(end<=lo+(a+1)*P)return "pass";
   if(end>hi+(a+1)*P)return "miss";
   return "ambiguous-deadline";
 }
 check(classify(0,20,10,110)==="ambiguous-release");
 check(classify(0,20,1010,1110)==="ambiguous-release");
 check(classify(0,20,50,1000)==="pass");
 check(classify(0,20,50,1010)==="ambiguous-deadline");
 check(classify(0,20,50,1020)==="ambiguous-deadline");
 check(classify(0,20,50,1021)==="miss");
 return {checks,nominal,phase,burst,stall};
}
console.log(JSON.stringify(run(),null,2));
