"use strict";
// Synthetic owner admission timing model; all times in microseconds.
function experiment(){
  const assert=(ok,msg)=>{if(!ok)throw Error(msg)};
  const modes=["immediate","bounded","defer"];
  const total=()=>({cases:0,accepted:0,lateImu:0,lateAccepted:0,attempts:0,workUs:0,coverageReject:0,overrunReject:0,waited:0});
  const sums=Object.fromEntries(modes.map(m=>[m,total()])), slices={}; let checks=0;
  function evaluate(c,mode){
    const {T,cap,capTime,ready,age,slack,unit,actualFactor}=c;
    const deadline=Math.min(capTime+age,ready+slack);
    const baseCost=200, imu=100, guard=100;
    function plan(t){
      const tick=Math.floor(t/T)*T,start=Math.max(t,tick+imu);
      const n=(tick-Math.floor(capTime/T)*T)/T;
      const cover= n>=0 && n<cap && tick>=capTime;
      const estimated=baseCost+n*unit;
      return {tick,start,n,cover,estimated,slotEnd:tick+T-guard};
    }
    let p=plan(ready), waited=false;
    const fits=p=>p.cover && p.start+p.estimated<=Math.min(p.slotEnd,deadline);
    if(mode==="defer"&&!fits(p)&&p.cover){
      p=plan(p.tick+T); waited=true;
    }
    if(!p.cover)return {accepted:false,coverageReject:true,attempt:false,waited};
    if(mode!=="immediate"&&!fits(p))return {accepted:false,attempt:false,waited};
    const work=baseCost+Math.ceil(p.n*unit*actualFactor),end=p.start+work;
    const lateImu=end>p.tick+T;
    const accepted=end<=deadline&&(mode==="immediate"||end<=p.slotEnd);
    return {accepted,lateImu,attempt:true,work,waited,overrunReject:mode!=="immediate"&&end>Math.min(p.slotEnd,deadline)};
  }
  function add(s,r){s.cases++;s.accepted+=+!!r.accepted;s.lateImu+=+!!r.lateImu;s.lateAccepted+=+(!!r.lateImu&&r.accepted);s.attempts+=+!!r.attempt;s.workUs+=r.work||0;s.coverageReject+=+!!r.coverageReject;s.overrunReject+=+!!r.overrunReject;s.waited+=+!!r.waited;}
  for(const T of [5000,2500,1000])for(const cap of [16,32,64])for(const off of [0,T/2])for(const lag of [10000,30000,60000])for(let phase=0;phase<20;phase++)for(const age of [40000,80000])for(const slack of [1000,5000])for(const unit of [20,80,200])for(const actualFactor of [1,1.5]){
    const c={T,cap,capTime:off,ready:off+lag+phase*T/20,age,slack,unit,actualFactor};
    const rr=Object.fromEntries(modes.map(m=>[m,evaluate(c,m)]));
    for(const m of modes){
      const r=rr[m];add(sums[m],r);
      const k=`${1000000/T}Hz cap${cap} factor${actualFactor}`;
      if(!slices[k])slices[k]=Object.fromEntries(modes.map(m=>[m,total()]));
      add(slices[k][m],r);
      if(m!=="immediate"){
        assert(!r.accepted||!r.lateImu,"guarded acceptance crossed tick");checks++;
        if(actualFactor===1){assert(!r.lateImu&&!r.overrunReject,"exact estimate violated budget");checks++;}
      }
      assert(!r.accepted||r.attempt,"accept without work");checks++;
    }
    assert(!rr.bounded.accepted||rr.defer.accepted,"defer lost a valid immediate result");checks++;
    assert(!rr.defer.accepted||rr.defer.attempt,"defer accepted without work");checks++;
  }
  // Independent integer sample counting at arbitrary phase.
  for(const T of [5000,2500,1000])for(const cap of [16,32,64])for(const off of [0,T/2])for(let n=0;n<80;n++){
    const tick=n*T, oldest=tick-(cap-1)*T;
    const expected=oldest<=off&&off<=tick;
    const formula=tick>=off&&n-Math.floor(off/T)<cap;
    assert(expected===formula,"ring coverage");checks++;
  }
  return {sums,slices,checks};
}
console.log(JSON.stringify(experiment(), null, 2));
