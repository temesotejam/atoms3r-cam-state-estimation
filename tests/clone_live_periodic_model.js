'use strict';
// Synthetic periodic release/coverage model; no RTOS or sensor measurements.
function model(){
  const start=200000,end=1200000,period=5000,work=150,delivery=250,maxAge=10000;
  function run(hz,capacity,lag,stall,skip){
    const step=1000000/hz, events=[]; let due=start,free=start,missed=0,history=0,duplicates=0,lastSample=-1,maxLate=0;
    const ready=t=>stall&&t>=300000&&t%100000<12000?t-t%100000+12000:t;
    while(due<end){
      const at=ready(Math.max(due,free));
      if(at>=end){missed+=Math.ceil((end-due)/period);break;}
      if(skip){const n=Math.floor((at-due)/period);missed+=n;due+=n*period;}
      maxLate=Math.max(maxLate,at-due);
      const sample=Math.floor((at-delivery)/step)*step;
      const oldest=sample-(capacity-1)*step,anchor=at-lag;
      const valid=anchor>=oldest&&anchor<=sample&&at-sample<=maxAge;
      if(!valid)history++;
      if(valid&&sample===lastSample)duplicates++;
      lastSample=valid?sample:-1;
      free=at+work;events.push({done:free,sample,valid});
      due+=period;
    }
    let i=0,latest=null,good=0,stale=0,invalid=0,repeated=0,prev=-1;const ages=[];
    for(let t=start+500;t<end;t+=1000){
      while(i<events.length&&events[i].done<=t)latest=events[i++];
      if(!latest||!latest.valid){invalid++;continue;}
      const age=t-latest.sample;
      if(age>maxAge){stale++;continue;}
      good++;ages.push(age);
      if(latest.sample===prev)repeated++;
      prev=latest.sample;
    }
    ages.sort((a,b)=>a-b);
    return {hz,capacity,lag,stall,skip,published:events.length,missed,history,duplicates,maxLate,good,stale,invalid,repeated,p95Age:ages.length?ages[Math.ceil(ages.length*.95)-1]:null,maxAge:ages.length?ages[ages.length-1]:null};
  }
  const rows=[];
  for(const hz of [200,400])for(const n of [16,32])for(const lag of [35000,60000])for(const stall of [false,true])for(const skip of [false,true])rows.push(run(hz,n,lag,stall,skip));
  const check=(v,m)=>{if(!v)throw Error(m);};
  for(const x of rows){
    check(x.good+x.stale+x.invalid===1000,"reader accounting");
    check(x.published+x.missed===200,"release accounting");
    check(x.maxAge===null||x.maxAge<=maxAge,"freshness");
    if(x.hz===400&&x.capacity===16&&x.lag===60000)check(x.history===x.published&&x.good===0,"coverage");
    if(!x.stall&&!(x.hz===400&&x.capacity===16&&x.lag===60000))check(x.good===1000&&x.history===0,"ideal");
    if(x.stall&&x.skip)check(x.missed===18,"skip count");
  }
  const a=rows.find(x=>x.hz===200&&x.capacity===16&&x.lag===60000&&x.stall&&x.skip);
  check(a.duplicates>0,"skipping releases does not ensure new IMU sample");
  return rows;
}
console.table(model());
