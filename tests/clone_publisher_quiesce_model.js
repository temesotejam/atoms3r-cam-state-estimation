'use strict';
// 119: publisher lifetime, finite interleavings (no hardware).
function runPublisherModel(){
  // A finite interleaving model; not a C++ memory model or an RTOS simulation.
  // stage: 0 idle, 1 admitted (tag/flight), 2 finish returned valid notice,
  // 3 queue published (notify pending), 4 epilogue (guard still held).
  function explore(safe, failMask){
    const initial={closed:false,released:false,stage:0,frames:0,queued:false,applied:0};
    const key=s=>JSON.stringify(s);
    const work=[{s:initial,path:[]}], seen=new Set([key(initial)]);
    const count={states:0,edges:0,earlyRelease:0,lateQueue:0,lateNotify:0,terminal:0,stopDiscard:0};
    let witness=null;
    for(let i=0;i<work.length;i++){
      const {s,path}=work[i]; count.states++;
      let out=0;
      function step(name,patch,bad){
        count.edges++;out++;
        const n={...s,...patch};const p=[...path,name];
        if(bad){count[bad]++; if(!witness && bad!=="earlyRelease")witness=p;}
        if(s.closed&&n.applied!==s.applied)throw Error("visual applied after stop");
        if(s.released&&!n.released)throw Error("reopened endpoint");
        if(safe&&(bad||n.released&&n.stage!==0||n.released&&n.queued))throw Error("safe invariant: "+p.join(" -> "));
        const k=key(n);if(!seen.has(k)){seen.add(k);work.push({s:n,path:p});}
      }
      if(!s.closed)step("owner closes pose admission",{closed:true});
      if(s.stage===0&&s.frames<3)step(s.closed?"other app frame only":"shared camera frame; pose enters",{frames:s.frames+1,stage:s.closed?0:1});
      if(s.stage===1)step(s.closed?"finish rejects closed tag":"finish returns valid notice",{stage:s.closed?4:2});
      if(s.stage===2){
        const fail=Boolean(failMask&(1<<(s.frames-1)));
        step(fail?"queue send fails":"queue overwrite",{stage:fail||s.released?4:3,queued:fail||s.released?s.queued:true},s.released?"lateQueue":null);
      }
      if(s.stage===3){
        step("notify returns success",{stage:4},s.released?"lateNotify":null);
        step("notify returns failure",{stage:4},s.released?"lateNotify":null);
      }
      if(s.stage===4)step("producer releases guard after final endpoint access",{stage:0});
      if(s.queued&&!s.released){
        if(s.closed)count.stopDiscard++;
        step(s.closed?"owner discards stopped notice":"owner processes notice",{queued:false,applied:s.applied+(s.closed?0:1)});
      }
      // Baseline mistakes readyToConfigure (flight cleared by finish) for
      // producer retirement. Safe design instead closes a stable subscriber
      // admission guard, waits for its entire publish/notify epilogue, drains,
      // then retires the endpoint. Other notification sources/worker are
      // assumed already quiescent here; tested separately in 117/118.
      if(s.closed&&!s.released&&!s.queued&&(safe?s.stage===0:s.stage!==1))
        step("owner retires pose endpoint",{released:true},s.stage!==0?"earlyRelease":null);
      if(!out){
        count.terminal++;
        if(!s.closed||!s.released||s.stage!==0||s.frames!==3||s.queued)
          throw Error("unexpected finite terminal "+key(s));
      }
    }
    return {count,witness};
  }
  const results={};
  for(const safe of [false,true]){
    const total={states:0,edges:0,earlyRelease:0,lateQueue:0,lateNotify:0,terminal:0,stopDiscard:0};
    let witness=null;
    for(let mask=0;mask<8;mask++){
      const r=explore(safe,mask);
      for(const k of Object.keys(total))total[k]+=r.count[k];
      if(!witness&&r.witness)witness=r.witness;
    }
    results[safe?"guard":"flightOnly"]={...total,witness};
  }
  if(!results.flightOnly.lateQueue||!results.flightOnly.lateNotify||results.guard.earlyRelease||results.guard.lateQueue||results.guard.lateNotify)
    throw Error("missing counterexample or safe violation");
  return results;
}
console.log(JSON.stringify(runPublisherModel(),null,2));
