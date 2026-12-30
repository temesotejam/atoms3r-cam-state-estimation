"use strict";
// Synthetic integer-us lease/overrun model; not RTOS or real CameraPool.
function experiment(){
 const W=100000,A=150000,G=1000,M=12000,O=8000,N=100;
 function check(v,m){if(!v)throw Error(m)}
 // Metadata abstraction of CameraPool: writer excludes latest and leased slots.
 // Copy/publish is instantaneous here; frame sequence is unique, not a lease ID.
 function run({slots=4,period=33333,mode="chunk",gap=0,release=200,scenario="clean"}={}){
  let now=0,next=0,seq=0,latest=-1,held=-1,app=-1,frame=Array(slots).fill(null);
  let accepted=[],optional=0,attempt=0,missed=0,overrun=0,pub=0,drop=0,exactMiss=0,leases=0,released=0,maxHold=0,holdStart=0,invalidTicket=0,lateRelease=0,stopDenied=0,afterStop=0;
  const stop=scenario==="stop"?3030000:scenario==="stop-extra"?3055000:Infinity, change=scenario==="ticket"?3030000:Infinity;
  function advance(t){
   check(t>=now,"monotonic time");
   while(next<=t){
    const i=frame.findIndex((_,j)=>j!==latest&&j!==held&&j!==app);
    if(i<0)drop++;
    else{frame[i]={seq:++seq,cap:Math.max(0,next-5000)};latest=i;pub++;if(app<0)app=i;}
    next+=period;
   }
   now=t;
  }
  function acquire(id){
   check(held<0,"one lease");
   const i=id===null?latest:frame.findIndex(f=>f&&f.seq===id);
   if(i<0){exactMiss++;return null}
   held=i;holdStart=now;leases++;return frame[i];
  }
  function give(){
   check(held>=0,"live lease");const pinned=frame[held];advance(now+release);check(frame[held]===pinned,"release preserves payload");
   maxHold=Math.max(maxHold,now-holdStart);held=-1;released++;
  }
  function room(end,cap,cost){return end-now>cost+G&&cap+A-now>cost+G}
  function generation(){return now<change?0:1}
  function active(){return now<stop}
  for(let w=0;w<N;w++){
   const start=w*W+20000,end=(w+1)*W;
   advance(Math.max(now,start));
   if(!active()){stopDenied++;continue}
   if(now>=end){missed++;continue}
   let f=acquire(null);if(!f)continue;
   const id=f.seq,cap=f.cap,g=generation(),prev=accepted[accepted.length-1];
   const newer=!prev||(id>prev.id&&cap>prev.cap);
   if(newer&&room(end,cap,M)){
    attempt++;
    const bad=w>=30&&w<40;
    const dur=bad&&scenario==="overrun"?190000:bad&&scenario==="release-edge"?79750:M;
    advance(now+dur);
    check(frame[held]===f,"leased payload identity");
    const done=now;give();
    if(done<end&&now>=end)lateRelease++;
    if(now>=end)overrun++;
    else if(!active())afterStop++;
    else if(g!==generation())invalidTicket++;
    else if(now<cap+A){accepted.push({id,cap,finish:now});}
   }else give();
   if(!active()||now>=end)continue;
   let pending=0, batchGeneration=generation();
   for(let j=0;j<4;j++){
    if(j>0){if(!room(end,cap,gap+O))break;advance(now+gap);}
    if(!active()||!room(end,cap,O))break;
    if(held<0){f=acquire(id);if(!f)break;}
    const before=generation();
    advance(now+O);
    check(frame[held]===f&&f.seq===id,"exact frame identity");
    if(mode==="chunk")give();
    if(now<end&&now<cap+A&&active()&&before===generation()){
     if(mode==="chunk")optional++;else pending++;
    }else break;
   }
   if(held>=0){give();if(now<end&&now<cap+A&&active()&&batchGeneration===generation())optional+=pending;}
  }
  check(held<0&&leases===released,"balanced lease");
  app=-1; // external reader retires at test teardown, never forced during work.
  for(let i=1;i<accepted.length;i++)check(accepted[i].finish>accepted[i-1].finish,"ordered output");
  for(let i=0;i<accepted.length;i++){
   const a=accepted[i];check(a.finish<a.cap+A&&a.finish<stop,"fresh/stop");
   if(i)check(a.id>accepted[i-1].id&&a.cap>accepted[i-1].cap,"new frame");
  }
  return {accepted:accepted.length,optional,attempt,missed,overrun,pub,drop,exactMiss,leases,released,maxHold,invalidTicket,lateRelease,stopDenied,afterStop};
 }
 const cases={};
 for(const scenario of ["clean","overrun","release-edge","stop","stop-extra","ticket"])
 for(const slots of [3,4])for(const period of [33333,100000])
 for(const mode of ["batch","chunk"])for(const gap of [0,15000,35000])
 for(const release of [0,200,2000]){
  const k=[scenario,slots,period,mode,gap,release].join("/");
  cases[k]=run({scenario,slots,period,mode,gap,release});
  if(slots===4)check(cases[k].drop===0,"4 slots 2 readers");
 }
 const select=k=>cases[k];
 const report={
 clean4batch:select("clean/4/33333/batch/0/200"),
 clean4chunk:select("clean/4/33333/chunk/0/200"),
 clean3batch:select("clean/3/33333/batch/0/200"),
 clean3chunk:select("clean/3/33333/chunk/0/200"),
 gap4batch:select("clean/4/33333/batch/15000/200"),
 gap4chunk:select("clean/4/33333/chunk/15000/200"),
 overrun4:select("overrun/4/33333/chunk/0/200"),

 edge4:select("release-edge/4/33333/chunk/0/2000"),
 stop4:select("stop/4/33333/chunk/0/200"),
 stopExtra4batch:select("stop-extra/4/33333/batch/0/200"),
 stopExtra4chunk:select("stop-extra/4/33333/chunk/0/200"),
 ticket4:select("ticket/4/33333/chunk/0/200")
 };
 check(report.overrun4.missed>0,"carry counterexample");
 check(report.edge4.lateRelease>0,"release deadline counterexample");
 check(report.ticket4.invalidTicket>0,"ticket counterexample");
 check(report.stop4.afterStop===1,"stop during mandatory");
 const entries=Object.entries(cases);
 const worstDrop=entries.reduce((a,b)=>b[1].drop>a[1].drop?b:a);
 const worstExact=entries.reduce((a,b)=>b[1].exactMiss>a[1].exactMiss?b:a);
 return {caseCount:entries.length,totalWindows:entries.length*N,worstDrop,worstExact,report};
}
console.log(JSON.stringify(experiment(), null, 2));
