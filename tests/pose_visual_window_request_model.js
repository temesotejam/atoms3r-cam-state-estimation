"use strict";
// Synthetic integer-ms model, not firmware or real-time proof.
function experiment(){
  const assert=(v,msg)=>{if(!v)throw Error(msg)};
  const modes=["ok","quality","miss","wrong"];
  const frame={1:80,2:110,3:150,4:155};
  const age=150, end=200;
  const fresh=(s,t)=>t>=frame[s]&&t-frame[s]<age;
  function candidate(oldConsumed){
    let req=null, lastRequested=1, lastUsed=oldConsumed?1:0, closed=false, stopped=false;
    let results=[null,null], active=[null,null], serial=0;
    return {
      open(w,s,t){if(stopped||closed||req||s<=lastRequested||s<=lastUsed||t>=end||!fresh(s,t))return false;
        req={w,s,id:++serial};lastRequested=s;return true;},
      retarget(s,t){if(stopped||closed||!req||active.some(Boolean)||s<=lastRequested||t>=end||!fresh(s,t))return false;
        req={w:req.w,s,id:++serial};lastRequested=s;results=[null,null];return true;},
      begin(c,t,budget){if(stopped||closed||!req||active[c]||results[c]||t+budget>=end||t+budget>=frame[req.s]+age)return null;
        const ticket={...req,c,attempt:++serial};active[c]=ticket;return ticket;},
      finish(k,mode,t){if(!k||active[k.c]!==k)return false;active[k.c]=null;
        if(stopped||closed||!req||k.id!==req.id||mode!=="ok"||t>=end||!fresh(k.s,t))return false;
        results[k.c]={...k,t};return true;},
      stop(){stopped=true;},close(){closed=true;},
      consume(w,t){if(stopped||closed||!req||w!==req.w||req.s<=lastUsed||t>=end||!fresh(req.s,t)||
        !results.every(x=>x&&x.id===req.id&&x.s===req.s&&x.w===w&&x.t<=t))return 0;
        lastUsed=req.s;return req.s;},
      retired(){return !active.some(Boolean);}
    };
  }
  const totals={conditions:0,legacyAccepted:0,legacyWrongWindow:0,strictAccepted:0,strictWrongWindow:0,recoveredSame:0,recoveredNew:0,strictAttempts:0,oracleChecks:0};
  for(const priorUsed of [false,true])for(const oldDeadline of [100,195])for(const requested of [1,2])
  for(const a of modes)for(const b of modes)for(const retry of ["none","same","new"])
  for(const ra of modes)for(const rb of modes)for(const stop of [false,true])for(const now of [170,200]){
    totals.conditions++;
    const g=candidate(priorUsed);
    const opened=g.open(2,requested,120);
    const init=[a,b], again=[ra,rb];
    const legacy=[{s:1,w:1,deadline:oldDeadline},{s:1,w:1,deadline:oldDeadline}];
    let attempts=0;
    function legacyFinish(c,mode,s){if(mode==="ok"&&s>legacy[c].s)legacy[c]={s,w:2,deadline:end};}
    function work(c,mode,t){const k=g.begin(c,t-5,5);if(k){attempts++;g.finish(k,mode,t);}}
    for(let c=0;c<2;c++){legacyFinish(c,init[c],requested);work(c,init[c],130);}
    if(retry==="same"){for(let c=0;c<2;c++)if(init[c]!=="ok"){legacyFinish(c,again[c],requested);work(c,again[c],160);}}
    if(retry==="new"){
      if(opened)assert(g.retarget(3,150),"retarget");
      else assert(g.open(2,3,150),"open replacement");
      for(let c=0;c<2;c++){legacyFinish(c,again[c],3);work(c,again[c],160);}
    }
    if(stop)g.stop();
    const result=g.consume(2,now);
    const expectedSeq=retry==="new"?3:requested;
    const eligible=now<end&&!stop&&(retry==="new"||requested===2);
    const expected=eligible&&(retry==="new"?again.every(x=>x==="ok"):
      init.every((x,c)=>x==="ok"||(retry==="same"&&again[c]==="ok")))?expectedSeq:0;
    assert(result===expected,"independent oracle");totals.oracleChecks++;
    assert(g.consume(2,now)===0,"duplicate");totals.oracleChecks++;
    if(result){totals.strictAccepted++;if(result!==expectedSeq)totals.strictWrongWindow++;
      if(retry==="same"&&init.some(x=>x!=="ok"))totals.recoveredSame++;
      if(retry==="new")totals.recoveredNew++;
    }
    totals.strictAttempts+=attempts;
    if(!stop&&legacy[0].s===legacy[1].s&&legacy[0].s>(priorUsed?1:0)&&now<end&&
       legacy.every(x=>now<x.deadline&&fresh(x.s,now))){
      totals.legacyAccepted++;
      if(legacy.some(x=>x.w!==2||x.s!==expectedSeq))totals.legacyWrongWindow++;
    }
  }
  let boundaries=0;
  for(const stop of [false,true])for(const close of [false,true])for(const t of [160,199,200,230]){
    const g=candidate(false);assert(g.open(2,2,120),"open");
    const a=g.begin(0,120,5),b=g.begin(1,120,5);
    assert(!g.retarget(3,150),"active retarget");
    assert(g.finish(a,"ok",130),"first");
    assert(!g.finish(a,"ok",130),"duplicate ticket");
    assert(!g.retired(),"active retirement");
    assert(g.finish(b,"miss",130)===false,"miss");
    assert(g.retarget(3,150),"drained retarget");
    const a2=g.begin(0,150,5),b2=g.begin(1,150,5);
    assert(!g.finish(a,"ok",155),"old ticket");
    if(stop)g.stop();if(close)g.close();
    assert(!g.retired(),"no early retirement");
    assert(g.finish(a2,"ok",t)===(t<200&&!stop&&!close),"finish A");
    assert(g.finish(b2,"ok",t)===(t<200&&!stop&&!close),"finish B");
    assert(g.retired(),"drain");
    assert(g.consume(1,t)===0,"wrong window");
    assert(g.consume(2,t)===(t<200&&!stop&&!close?3:0),"consume");
    boundaries++;
  }
  return {...totals,boundaries};
}
console.log(JSON.stringify(experiment()));
