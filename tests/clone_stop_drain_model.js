// 117: finite cooperative shutdown model; node tests/clone_stop_drain_model.js
function exploreStop() {
  // Finite asynchronous model, not a scheduler. No polling stutter edges.
  // w: 0 at step boundary, 1 processing/lease, 2 local ACK, 3 send epilogue.
  function explore(initialRequest, failures, naive) {
    const init={stop:0,o:initialRequest,q:initialRequest,w:0,a:0,permit:0,exit:0,seen:0,f:failures};
    const key=s=>JSON.stringify(s);
    const queue=[{s:init,trace:[]}], visited=new Set([key(init)]);
    let edges=0, terminal=0, bad=0, stranded=0, earlyPermit=0, example=null;
    for(let i=0;i<queue.length;i++){
      const {s,trace}=queue[i], next=[];
      const add=(name,patch)=>next.push([name,{...s,...patch}]);
      if(!s.stop)add("owner stop (close dispatch)",{stop:1});
      if(s.stop&&!s.o&&!s.permit)add("owner permit",{permit:1});
      if(!s.exit){
        if(s.w===0&&s.q)add("worker receive",{q:0,w:1});
        if(s.w===1)add("worker release leases; form ACK",{w:2});
        if(s.w===2){
          if(s.f)add("ACK send fails",{f:s.f-1});
          else if(!s.a)add("ACK publish",{a:1,w:3});
        }
        if(s.w===3)add("worker finishes send epilogue",{w:0});
        if((!naive&&s.permit&&s.w===0)||(naive&&s.stop&&(s.w===0||s.w===2)))
          add("worker exits",{exit:1});
      }
      if(s.a)add("owner consumes matching ACK",{a:0,o:0});
      if(s.exit&&!s.seen)add("owner observes worker stopped",{seen:1});
      if(s.permit&&s.w===3)earlyPermit++;
      if(s.exit&&(s.q||s.w!==0||s.o)){
        bad++;if(!example)example=trace;
      }
      if(!next.length){
        terminal++;
        if(!s.seen||s.o||s.q||s.w||s.a)stranded++;
      }
      for(const [name,t] of next){
        edges++;
        const k=key(t);
        if(!visited.has(k)){visited.add(k);queue.push({s:t,trace:[...trace,name]});}
      }
    }
    return {states:visited.size,edges,terminal,bad,stranded,earlyPermit,example};
  }
  const result={scenarios:0,safeStates:0,safeEdges:0,safeTerminal:0,safeBad:0,safeStranded:0,permitDuringEpilogue:0,naiveBad:0,naiveStranded:0,counterexample:null};
  for(const req of [0,1])for(let f=0;f<=4;f++){
    const a=explore(req,f,false),b=explore(req,f,true);
    result.scenarios++;
    result.safeStates+=a.states;result.safeEdges+=a.edges;result.safeTerminal+=a.terminal;
    result.safeBad+=a.bad;result.safeStranded+=a.stranded;result.permitDuringEpilogue+=a.earlyPermit;
    result.naiveBad+=b.bad;result.naiveStranded+=b.stranded;
    if(!result.counterexample&&b.example)result.counterexample=b.example;
  }
  if(result.safeBad||result.safeStranded||!result.naiveStranded||!result.permitDuringEpilogue)
    throw Error("shutdown model invariant failed");
  return result;
}
console.log(JSON.stringify(exploreStop(),null,2));
