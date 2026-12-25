'use strict';
// Run: node tests/clone_stop_integration_model.js
function run(){
  // State starts at serialized stopVisual + publisher.close + stopRequest.
  // pub: remaining publish/notify boundaries; w: idle/request/compute/local ACK/
  // queued ACK epilogue/boundary/quiescent/OS retirement proof.
  const assert=(ok,msg)=>{if(!ok)throw Error(msg)};
  function explore(initial,guard){
    const states=[initial], ids=new Map([[JSON.stringify(initial),0]]), reverse=[[]];
    let edges=0,bad=0,release=0,lateRelease=0,quarantined=0,first=null;
    const valid=s=>s.pub===0&&!s.sender&&!s.pending&&!s.ack&&s.w===7&&s.ownerDone&&!s.fault;
    for(let i=0;i<states.length;i++){
      const s=states[i];
      if(s.freed){release++;if(s.timeout)lateRelease++;continue;}
      const add=(event,patch)=>{
        const n={...s,...patch},key=JSON.stringify(n);
        if(event==="free"&&!valid(s)){
          bad++;if(!first)first={event,before:s};
          if(guard)throw Error("unsafe release");
        }
        if(!ids.has(key)){ids.set(key,states.length);states.push(n);reverse.push([]);}
        reverse[ids.get(key)].push(i);edges++;
      };
      if(s.pub>0)add("publisher_step",{pub:s.pub-1});
      if(s.sender)add("last_external_notify_done",{sender:false});
      if(s.w===1)add("worker_receive",{w:2});
      if(s.w===2)add("worker_finish_lease",{w:3});
      if(s.w===3){
        if(s.retries>0)add("ack_fail",{retries:s.retries-1});
        if(s.retries===0)add("ack_publish",{ack:true,w:4});
        // retries==-1 is a permanent failure, represented by no progress
        // edge (arbitrarily many failed attempts do not change safety state).
      }
      if(s.w===4)add("worker_notify_epilogue_done",{w:5});
      if(s.ack&&!s.ownerDone)add("owner_drain_matching_ack",{ack:false,pending:false});
      if(!s.timeout)add("timeout",{timeout:true});
      if(!s.fault&&!s.ownerDone)add("queue_integrity_fault",{fault:true});
      if(!s.permit&&!s.pending&&!s.fault&&!s.ownerDone)
        add("permit",{permit:true});
      if(s.permit&&(s.w===0||s.w===5))add("worker_quiescent",{w:6});
      if(s.w===6&&!s.sender&&!s.pub&&!s.pending&&!s.ack&&s.ownerDone)
        add("worker_os_retirement_confirmed",{w:7});
      if(s.permit&&s.w===6&&!s.pending&&!s.ack&&!s.pub&&!s.sender&&!s.ownerDone)
        add("owner_last_pipeline_access",{ownerDone:true});
      if(guard?valid(s):(!s.pending&&!s.pub||s.timeout))
        add("free",{freed:true});
      if(s.fault||s.retries===-1&&s.w===3)quarantined++;
    }
    // Existential completion under the finite abstract transition model.
    // No claim of real scheduler fairness or bounded termination.
    const can=new Set(), todo=[];
    for(let i=0;i<states.length;i++)if(states[i].freed){can.add(i);todo.push(i)}
    for(let j=0;j<todo.length;j++)for(const p of reverse[todo[j]])
      if(!can.has(p)){can.add(p);todo.push(p)}
    let blockedHealthy=0;
    for(let i=0;i<states.length;i++){
      const s=states[i];
      if(!s.fault&&!(s.retries===-1&&s.pending)&&!can.has(i))blockedHealthy++;
      if(guard&&s.freed)assert(!s.fault&&!s.pending,"fault/pending freed");
    }
    return {states:states.length,edges,bad,release,lateRelease,quarantined,blockedHealthy,first};
  }
  const phases=[[0,false,false],[1,true,false],[2,true,false],[3,true,false],[4,true,true],[4,false,false],[5,true,true],[5,false,false]];
  let totals=[{},{}],cases=0,first=null;
  for(const [w,pending,ack] of phases)for(const pub of [0,1,2])for(const sender of [false,true])for(const retries of [0,1,4,-1]){
    if(w!==1&&w!==2&&w!==3&&retries!==0)continue;
    const initial={pub,sender,w,pending,ack,retries,permit:false,ownerDone:false,timeout:false,fault:false,freed:false};
    cases++;
    for(let k=0;k<2;k++){
      const a=explore(initial,k===1);
      for(const [key,val] of Object.entries(a))if(typeof val==="number")totals[k][key]=(totals[k][key]||0)+val;
      if(k===0&&!first&&a.first)first=a.first;
      if(k===1){assert(a.bad===0,"guard bad");assert(a.blockedHealthy===0,"healthy state without completion path")}
    }
  }
  assert(totals[0].bad>0&&totals[1].lateRelease>0,"missing discriminating cases");
  return {cases,baseline:totals[0],guarded:totals[1],first};
}
console.log(JSON.stringify(run(),null,2));
