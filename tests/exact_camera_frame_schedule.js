// Deterministic schedule thought experiment, not a device benchmark.
function exactFrameSchedule(){
 const rows=[];
 for(const hz of [10,30])for(const lag of [5,20,30]){
  const period=hz===10?100000:33333,copy=2000;
  let latest=0,exact=0,latestDeadline=0,exactDeadline=0,wrong=0;
  for(let jitter=0;jitter<=60;jitter++){
   const start=1000*(lag+jitter),deadline=start+8000<=50000;
   // Four slots, no other leases; first-free reserve alternates slots 0,1.
   const slots=[1,0,0,0];let newest=0;
   for(let k=1;k<=4;k++){
    if(k*period-copy>start)break;
    const slot=slots.findIndex((_,i)=>i!==newest);
    slots[slot]=0; // writing can destroy old payload before publication
    if(k*period<=start){slots[slot]=k+1;newest=slot;}
    else break;
   }
   const l=slots[newest]===1,e=slots.includes(1);
   if(l!== (start<period)||e!==(start<2*period-copy)||l&&!e)throw Error("model");
   latest+=+l;exact+=+e;wrong+=+!l;
   latestDeadline+=+(l&&deadline);exactDeadline+=+(e&&deadline);
  }
  rows.push({hz,lag,latest,exact,wrong,latestDeadline,exactDeadline});
 }
 return rows;
}
console.log(JSON.stringify(exactFrameSchedule(),null,2));
