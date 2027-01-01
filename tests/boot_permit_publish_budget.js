// Synthetic contract model, not a scheduler or firmware benchmark.
function experiment(){
 const MAX=(1n<<64n)-1n, cap=3000000n, freshness=20000n, prepBound=200n, tailBound=20n;
 const min=(...x)=>x.reduce((a,b)=>a<b?a:b);
 // Return remaining slack without adding to a uint64_t timestamp.
 function remaining(start,end,ready,now){
   if(now<start||now<ready||now>end||now-start>cap||now-ready>freshness)return null;
   return min(end-now,cap-(now-start),freshness-(now-ready));
 }
 function expired(start,end,ready,now){
   if(now<start)return true; // fail closed; epoch change is a separate owner operation
   if(now>end||now-start>cap)return true;
   return ready!==null&&(now<ready||now-ready>freshness);
 }
 const rows={bounded:{n:0,oracle:0,entry:[0,0,0],reserve:[0,0,0],late:[0,0,0]},overrun:{n:0,oracle:0,entry:[0,0,0],reserve:[0,0,0],late:[0,0,0]},tailBounded:{n:0,oracle:0,entry:[0,0,0],reserve:[0,0,0],late:[0,0,0]}};
 let checks=0, cases=0, expiration=0;
 const check=(b)=>{++checks;if(!b)throw Error("contract assertion "+checks)};
 function add(row,key,ok,oracle){if(ok)row[key][0]++;if(ok&&!oracle)row[key][1]++;if(!ok&&oracle)row[key][2]++;}
 for(const start of [0n,1000000n,MAX-3100000n,MAX-2000000n])
 for(const age of [2000000n,2010000n,2999990n,3000000n]){
   const ready=start+age;if(ready>MAX)continue;
   for(const e of [0n,1n,20n,220n,1000n,19999n,20000n,30000n]){
     const end=min(MAX,ready+e), deadline=min(end,start+cap,ready+freshness);
     for(const slack of [-1n,0n,1n,19n,20n,21n,100n,219n,220n,221n,1000n,19999n,20000n,20001n]){
       const now=deadline-slack;if(now<0n||now>MAX)continue;
       const valid=now>=ready&&now>=start&&now<=deadline;
       const r=remaining(start,end,ready,now);
       check((r!==null)===valid);if(valid)check(r===deadline-now);
       check(expired(start,end,ready,now)===!valid);++expiration;
       check(expired(start,end,null,now)===(now<start||now>min(end,start+cap)));++expiration;
       for(const prep of [0n,20n,100n,200n,1000n,5000n])
       for(const tail of [0n,10n,20n,21n,100n,1000n]){
         const staged=now+prep,published=staged+tail;
         if(published>MAX)continue; ++cases;
         const oracle=valid&&published<=deadline;
         const entry=r!==null;
         const reserve=r!==null&&r>=prepBound+tailBound;
         const s=remaining(start,end,ready,staged);
         const late=entry&&s!==null&&s>=tailBound;
         if(prep<=prepBound&&tail<=tailBound)check(!reserve||oracle);
         if(tail<=tailBound)check(!late||oracle);
         check(!reserve||entry);check(!late||entry);
         const groups=[prep<=prepBound&&tail<=tailBound?"bounded":"overrun"];
         if(tail<=tailBound)groups.push("tailBounded");
         for(const group of groups){const row=rows[group];++row.n;if(oracle)++row.oracle;add(row,"entry",entry,oracle);add(row,"reserve",reserve,oracle);add(row,"late",late,oracle);}
       }
     }
   }
 }
 // Cancellation before the owner-linearized publication prevents commit;
 // an event still waiting in another task's queue cannot be assumed observed.
 const cancelAt=[0n,50n,100n,101n,200n,201n,300n];
 let priorCancel=0, lateCancel=0;
 for(const t of cancelAt){const publication=200n;const cancelled=t<=publication;if(cancelled)++priorCancel;else ++lateCancel;check(cancelled===(t<=200n));}
 check(rows.bounded.entry[1]>0&&rows.bounded.reserve[1]===0&&rows.bounded.late[1]===0);
 check(rows.overrun.reserve[1]>0&&rows.overrun.late[1]>0&&rows.tailBounded.late[1]===0);
 return {cases,checks,expiration,rows,ownerOrderIllustration:{priorCancel,lateCancel}};
}
console.log(JSON.stringify(experiment(),null,2));
