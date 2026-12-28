"use strict";
// Synthetic owner-serialized contract model; no target execution.
function experiment(){
  let checks=0,cases=0,legacyFalse=0,guardFalse=0,tiltOnly=0,fullRecovered=0,oldRejected=0,staleRejected=0;
  const ck=(x)=>{++checks;if(!x)throw Error("assertion "+checks);};
  // Reference contract, owner serialized. Generations are bounded JS integers here.
  // A full anchor requires independently observable heading; relative rotation is not one.
  const newState=()=>({epoch:1,rev:1,gen:1,open:true,axes:3,quality:1,time:100,mail:null});
  const token=s=>({epoch:s.epoch,rev:s.rev,gen:s.gen});
  const match=(s,t)=>t.epoch===s.epoch&&t.rev===s.rev&&t.gen===s.gen;
  const invalidate=s=>{s.gen++;s.mail=null;};
  const close=s=>{invalidate(s);s.open=false;};
  const rebase=(s,continuous)=>{ck(!s.open);s.epoch++;s.rev++;invalidate(s);if(!continuous)s.axes=0;};
  const gap=s=>{invalidate(s);s.axes=0;};
  const step=(s,t,q)=>{s.time=t;s.quality=Math.max(s.quality,q);};
  const anchor=(s,kind,valid,t)=>{if(!s.open||!valid||t!==s.time)return false;
    if(kind==="relative")return false;
    invalidate(s);
    // Fresh independently validated anchor starts a new quality history for full pose.
    // Tilt-only deliberately retains worst full-pose thermal provenance.
    if(kind==="full"){s.axes=3;s.quality=0;}
    else {s.axes|=1;}
    return true;
  };
  const publish=(s,t,sample,valid)=>{if(!s.open||!match(s,t)||sample!==s.time)return false;
    s.mail={...t,sample,axes:valid?s.axes:0,quality:s.quality};return true;};
  const read=(s,now,maxAge,strict)=>{const v=s.mail;
    if(!s.open||!v||!match(s,v)||now<v.sample||now-v.sample>maxAge)return 0;
    return strict&&v.quality>=2?0:v.axes;
  };
  for(const continuous of [false,true])
  for(const gapAfter of [false,true])
  for(const q of [1,2,3])
  for(const kind of ["none","relative","tilt","full"])
  for(const evidence of [false,true])
  for(const oldAnchor of [false,true])
  for(const strict of [false,true])
  for(const age of [0,20,21])
  for(const delayOrder of [0,1,2]){
    cases++;
    const s=newState(),old=token(s);
    ck(publish(s,old,100,true));ck(read(s,100,20,strict)===3);
    close(s);ck(read(s,100,20,strict)===0);ck(!publish(s,old,100,true));
    rebase(s,continuous);s.open=true;
    const beforeGap=token(s);
    if(gapAfter)gap(s);
    step(s,110,q);
    if(delayOrder===0){ck(!publish(s,old,110,true));oldRejected++;}
    if(gapAfter)ck(!publish(s,beforeGap,110,true));
    const ok=kind!=="none"&&kind!=="relative"&&evidence&&!oldAnchor;
    if(kind!=="none")ck(anchor(s,kind,evidence,oldAnchor?100:110)===ok);
    if(delayOrder===1){ck(!publish(s,old,110,true));oldRejected++;}
    const current=token(s);
    ck(!publish(s,current,100,true));ck(publish(s,current,110,true));
    if(delayOrder===2){ck(!publish(s,old,110,true));oldRejected++;}
    // Independent expected-state expression.
    const broken=!continuous||gapAfter;
    const full=ok&&kind==="full";
    const tilt=ok&&kind==="tilt";
    const axes=full||!broken?3:tilt?1:0;
    const out=age>20||(strict&&q>=2&&!full)?0:axes;
    ck(read(s,110+age,20,strict)===out);
    ck(read(s,109,20,strict)===0);
    if(age>20){ck(read(s,110+age,20,strict)===0);staleRejected++;}
    if(broken&&!full&&age<=20&&(!strict||q===1)){
      legacyFalse++;if(read(s,110+age,20,strict)===3)guardFalse++;
    }
    if(out===1)tiltOnly++;
    if(broken&&full&&out===3)fullRecovered++;
    // A subsequent locally good step or revision alone must not clear a gap.
    step(s,120,1);ck(publish(s,token(s),120,true));
    ck(read(s,120,20,strict)===(strict&&q>=2&&!full?0:axes));
    // Rejected results must replace, not leave, the previous valid snapshot.
    ck(publish(s,token(s),120,false));ck(read(s,120,20,strict)===0);
  }
  ck(guardFalse===0&&legacyFalse>0&&tiltOnly>0&&fullRecovered>0);
  return {cases,checks,legacyFalse,guardFalse,tiltOnly,fullRecovered,oldRejected,staleRejected};
}
console.log(JSON.stringify(experiment()));
