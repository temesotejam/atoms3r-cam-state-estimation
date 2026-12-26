"use strict";
// 134: deterministic synthetic model, no hardware or C++ execution.
function run(){
  const assert=(x,m)=>{if(!x)throw Error(m);};
  // All time units are us. Independent producer; owner alone mutates history.
  // One ordered bounded software queue, drop newest when full. No sensor FIFO model.
  function simulate({hz,capacity,historySize,budget,stall,phase,lag,policy,loss=false}){
    const T=1000000/hz, P=5000, stop=1000000, pre=100000;
    let seq=0,queue=[],history=[],last=0,nextSample=phase,generated=0,dropped=0,drained=0,peak=0;
    let slots=0,skipped=0,valid=0,gap=0,stale=0,age=0,wait=0,maxAge=0,maxDrain=0,firstRecovery=null,missed=0;
    const append=(s)=>{history.push({...s,broken:last!==0&&s.seq!==last+1});last=s.seq;if(history.length>historySize)history.shift();};
    // Warm up history without using future samples.
    for(;nextSample<pre;nextSample+=T){append({t:nextSample,seq:++seq});}
    const end=pre+stop;
    for(let t=pre;t<end;t+=P){
      for(;nextSample<=t;nextSample+=T){
        const s={t:nextSample,seq:++seq};generated++;
        if(loss&&nextSample>=pre+500000&&nextSample<pre+500000+T){missed++;continue;}
        if(queue.length===capacity){dropped++;if(policy==="oldest")queue.shift();else continue;}
        queue.push(s);peak=Math.max(peak,queue.length);
      }
      slots++;
      const blocked=t>=pre+200000&&t<pre+200000+stall;
      if(blocked){skipped++;continue;}
      const batch=queue.splice(0,budget);maxDrain=Math.max(maxDrain,batch.length);
      for(const s of batch){append(s);drained++;}
      const anchor=t-lag, newest=history.at(-1);
      let status="valid";
      if(t-newest.t>10000)status="age";
      else if(anchor>newest.t)status="wait";
      else if(anchor<history[0].t)status="stale";
      else for(let i=1;i<history.length;i++){
        const a=history[i-1],b=history[i];
        if(b.t<=anchor)continue;
        if(b.broken||b.t-a.t>7000){status="gap";break;}
      }
      if(status==="valid"){
        valid++;maxAge=Math.max(maxAge,t-newest.t);
        // Independent oracle: true input sequence must exist for every replay interval.
        for(let i=1;i<history.length;i++)if(history[i].t>anchor){
          assert(history[i].seq===history[i-1].seq+1,"unmarked sequence loss");
        }
        if(t>=pre+200000+stall&&firstRecovery===null)firstRecovery=t-(pre+200000+stall);
      }else if(status==="gap")gap++;
      else if(status==="stale")stale++;
      else if(status==="age")age++;
      else wait++;
    }
    assert(slots===skipped+valid+gap+stale+age+wait,"slot accounting");
    assert(generated===dropped+drained+queue.length+missed,"queue accounting");
    assert(peak<=capacity&&maxDrain<=budget,"bound");
    return {slots,skipped,valid,gap,stale,age,wait,dropped,peak,maxAge,maxDrain,firstRecovery,missed};
  }
  let checks=0, summary=[];
  for(const hz of [200,400])for(const historySize of [16,32])for(const lag of [35000,60000])
  for(const stall of [0,12000,30000,60000])for(const capacity of [1,4,8,16,32])
  for(const budget of [2,4,8,32])for(const policy of ["newest","oldest"])for(const phase of [0,500,1000,1500,2000]){
    const v=simulate({hz,capacity,historySize,budget,stall,phase,lag,policy});checks++;
    if(hz===200&&historySize===16&&lag===35000&&stall===0&&capacity>=4)assert(v.valid===200,"baseline 200Hz");
    if(hz===400&&historySize===16&&lag===60000)assert(v.valid===0,"insufficient history");
    if(stall===0&&capacity>=4&&budget>=4)assert(v.dropped===0,"unexpected baseline loss");
  }
  for(const hz of [200,400])for(const stall of [12000,30000,60000])
  for(const capacity of [1,4,8,16,32]){
    const historySize=hz===200?16:32,lag=35000,budget=8,policy="newest";
    const values=[0,500,1000,1500,2000].map(phase=>simulate({hz,capacity,historySize,budget,stall,phase,lag,policy}));
    summary.push({hz,stall,capacity,validMin:Math.min(...values.map(v=>v.valid)),dropMax:Math.max(...values.map(v=>v.dropped)),peakMax:Math.max(...values.map(v=>v.peak)),recoveryMax:Math.max(...values.map(v=>v.firstRecovery??Infinity))});
  }
  // A lost sample at 400Hz leaves a 5ms gap, below the 7ms threshold.
  const lost=simulate({hz:400,capacity:8,historySize:32,budget:8,stall:0,phase:0,lag:35000,policy:"newest",loss:true});
  assert(lost.missed===1&&lost.gap>0,"sequence loss must invalidate even if time gap acceptable");
  const good=simulate({hz:400,capacity:8,historySize:32,budget:8,stall:0,phase:0,lag:35000,policy:"newest"});
  assert(good.valid===200&&good.gap===0,"loss-free baseline");
  return {checks,summary,lost,good};
}
console.log(JSON.stringify(run(),null,2));
