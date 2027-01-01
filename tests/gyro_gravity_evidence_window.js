// #268 Synthetic evidence transport; node tests/gyro_gravity_evidence_window.js
function experiment(){
 const TTL=300,tick=50,N=256;
 let checks=0;const ck=(x,m)=>{checks++;if(!x)throw Error(m)};
 const arms=["arrival","end","whole"],scenarios=["clean","pulse","persistent","rotation"];
 function newState(){return {v:null,s:null,epoch:0}}
 function reset(st,e){st.v=st.s=null;st.epoch=e}
 function ingest(st,p,now,arm){
  const key=p.kind;
  if(arm!=="arrival"){
   if(p.epoch!==st.epoch||p.start>p.end||p.end>now||p.start<st.epoch*2000||p.end>=(st.epoch+1)*2000)return false;
   const prev=st[key];if(prev&&(p.seq<=prev.seq||p.end<=prev.end))return false;
  }
  st[key]={...p,arr:now};return true;
 }
 function label(st,t,arm){
  function fresh(p,pos){return p&&(arm==="arrival"?t-p.arr:t-((arm==="whole"&&pos)?p.start:p.end))<=TTL}
  if(fresh(st.v,false)&&st.v.state==="M")return "M";
  if(fresh(st.s,false)&&st.s.state==="M")return "M";
  if(fresh(st.s,true)&&st.s.state==="S")return "S";
  return "U";
 }
 for(const a of ["end","whole"]){
  const s=newState();const p={kind:"v",state:"L",start:0,end:100,epoch:0,seq:1};
  ck(ingest(s,p,100,a)&&label(s,100,a)==="U","low no positive");
  ck(!ingest(s,p,150,a),"duplicate");
  ck(!ingest(s,{...p,seq:2,end:200},150,a),"future");
  ck(!ingest(s,{...p,seq:2,start:120},150,a),"invalid window");
  ck(ingest(s,{...p,seq:3,end:150,state:"M"},150,a),"new");
  ck(!ingest(s,{...p,seq:2,end:125},160,a),"reordered");
  ck(ingest(s,{kind:"s",state:"S",start:150,end:300,epoch:0,seq:1},300,a),"independent");
  ck(label(s,450,a)==="M","end TTL and veto priority");
  ck(label(s,451,a)===(a==="end"?"S":"U"),"positive interval");
  reset(s,1);
  ck(!ingest(s,{...p,seq:100},2050,a)&&label(s,2050,a)==="U","epoch");
  ck(!ingest(s,{...p,epoch:1,start:1950,end:2050,seq:1},2050,a),"cross boundary");
 }
 function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return s/4294967296}}
 const rows=[];
 for(const scenario of scenarios)for(const delay of [0,100,300])for(const arm of arms){
  let dirtyN=0,dirtyS=0,cleanN=0,cleanS=0,cleanM=0,received=0,dropped=0,oldEpochAccepted=0,reorderedAccepted=0,wrongEpochUses=0;
  for(let i=0;i<N;i++){
   const u=rng(0x125ac07f^Math.imul(i+1,0x9e3779b9));
   const dirty=t=>scenario==="pulse"?(t>=800&&t<1400||t>=2600&&t<3200):scenario==="persistent"?t>=800:false;
   const packets=[];let seq=0;const falseLow=u()<.05;
   for(let end=200;end<4000;end+=200){
    const epoch=Math.floor(end/2000);for(const kind of ["v","s"]){
     const span=kind==="v"?300:100;const start=end-span;if(start<epoch*2000)continue;
     let d=false;for(let t=start;t<=end;t+=tick)d||=dirty(t);
     if(u()<.1)continue;
     const state=kind==="v"?(d&&!falseLow?"M":"L"):(d?"M":"S");
     // Independent source is oracle over the capture interval; arrival jitter, duplication and reorder are synthetic.
     const p={kind,state,start,end,epoch,seq:++seq,arr:end+delay+tick*Math.floor(u()*7)};
     packets.push(p);if(u()<.15)packets.push({...p,arr:p.arr+tick*(1+Math.floor(u()*6))});
    }
   }
   packets.sort((a,b)=>a.arr-b.arr||a.seq-b.seq);
   const st=newState();let j=0;
   for(let t=0;t<4000;t+=tick){
    if(t===2000)reset(st,1);
    while(j<packets.length&&packets[j].arr<=t){
     const p=packets[j++],prev=st[p.kind],old=p.epoch!==st.epoch,rev=prev&&p.seq<=prev.seq;
     const ok=ingest(st,p,t,arm);received++;dropped+=+!ok;oldEpochAccepted+=+(ok&&old);reorderedAccepted+=+(ok&&!!rev);
    }
    const l=label(st,t,arm);
    if(dirty(t)){dirtyN++;dirtyS+=+(l==="S")}else{cleanN++;cleanS+=+(l==="S");cleanM+=+(l==="M")}
    if(l==="S"){ck(st.s?.state==="S","positive independent only");wrongEpochUses+=+(st.s.epoch!==st.epoch)}
    if(arm!=="arrival"){ck(!st.v||st.v.epoch===st.epoch,"v epoch");ck(!st.s||st.s.epoch===st.epoch,"s epoch");if(l==="S")ck(t-(arm==="whole"?st.s.start:st.s.end)<=TTL,"source TTL")}
   }
  }
  if(arm!=="arrival")ck(oldEpochAccepted===0&&reorderedAccepted===0&&wrongEpochUses===0,"strict contract");
  rows.push({scenario,delay,arm,dirtyN,dirtyS,cleanN,cleanS,cleanM,received,dropped,oldEpochAccepted,reorderedAccepted,wrongEpochUses})
 }
 return {N,checks,rows}
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
