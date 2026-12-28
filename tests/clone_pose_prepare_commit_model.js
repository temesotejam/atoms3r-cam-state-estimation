// #187 deterministic scalar model. Run: node tests/clone_pose_prepare_commit_model.js
function run(){
  const assert=(ok,msg)=>{if(!ok)throw Error(msg)};
  const same=(a,b)=>a.every((x,i)=>x===b[i]);
  // Scalar abstraction of #186, seconds and radians. No float32 rounding or C++ execution.
  function bound(p,b,now){
    if(now<p.target||now-p.ticket[3]>Math.min(p.issued.age,b.age))return Infinity;
    const h=(p.target-p.ticket[3])*1e-6,d=(now-p.target)*1e-6;
    const e=Math.max(p.issued.e,b.e), A=Math.max(p.issued.A,b.A);
    const a=Math.abs(p.rate*h);
    if(a>.5)return Infinity;
    return Math.max(p.added,Math.max(p.issued.reserve,b.reserve)+h*(e+A*h/2)+a*a*a/12)+d*(Math.abs(p.rate)+e+A*(h+d/2));
  }
  const fits=(p,b,now)=>bound(p,b,now)<=Math.min(p.issued.allowed,b.allowed);
  const readable=(s,now)=>s.valid&&now>=s.currentSample&&now>=s.built&&now-s.ticket[3]<=s.gyroAge&&now-s.observed<=s.thermalAge;
  const counts={cases:0,issued:0,prepared:0,committed:0,ordinaryAdvance:0,naiveAccepted:0,naiveContractViolations:0,naivePhysicalOrFreshnessViolations:0,missingRevisionViolations:0,missingDeadlineViolations:0,missingOwnerViolations:0,missingTicketViolations:0,rejectedAfterPrepare:0,guardViolations:0,truthChecks:0};
  const byEvent={};
  const events=["none","advance","replace","gap","reinit","tighten","relax","policyABA","stale","clockReverse"];
  for(const rate of [0,4,10])for(const h of [0,1000,5000])for(const preDelay of [0,500])
  for(const slack of [0,500,2000])for(const delay of [0,250,500,2000,2500])
  for(const origE of [.1,1])for(const curE of [.1,1])for(const gyroAge of [6000,12000])
  for(const thermalAge of [5500,10000])for(const event of events){
    counts.cases++;
    const t=100000, target=t+h, prep=target+preDelay, horizon=prep+slack;
    const ticket=[1,1,1,t];
    const issued=Object.freeze({e:origE,A:30,allowed:.035,reserve:.0001,age:12000});
    const current=Object.freeze({...issued,e:curE});
    const a=Math.abs(rate*h*1e-6);
    const added=issued.reserve+h*1e-6*(issued.e+issued.A*h*1e-6/2)+a*a*a/12;
    const p=Object.freeze({owner:1,ticket:Object.freeze(ticket),target,rate,added,issued});
    const s={owner:1,ticket,currentSample:t,built:t,observed:t-500,gyroAge,thermalAge,valid:true,revision:1,budget:current};
    if(!readable(s,target)||!fits(p,issued,target))continue;
    counts.issued++;
    const now=event==="clockReverse"?prep-1:prep+delay;
    const q={...s};
    if(event==="advance")q.currentSample=now;
    if(event==="replace"){q.ticket=[1,1,1,t+1];q.currentSample=t+1;q.built=t+1;}
    if(event==="gap"||event==="stale")q.valid=false;
    if(event==="reinit")q.owner=2; // deliberately collide all ticket/time fields
    if(event==="tighten"){q.revision++;q.budget={...current,e:2,allowed:.02};}
    if(event==="relax"){q.revision++;q.budget={...current,e:0,allowed:.05};}
    if(event==="policyABA")q.revision+=2; // equal final values, but intervening updates
    const atPrep=readable(s,prep)&&fits(p,current,prep);
    const prepared=atPrep&&fits(p,current,horizon)&&readable(s,horizon);
    // prepare horizon check is arithmetic against current snapshot, not a promise of future validity.
    if(prepared)counts.prepared++;
    const ownerOK=q.owner===p.owner,ticketOK=same(q.ticket,p.ticket);
    const fresh=readable(q,now),revOK=q.revision===s.revision,deadlineOK=now>=prep&&now<=horizon;
    const guard=prepared&&ownerOK&&ticketOK&&fresh&&revOK&&deadlineOK;
    const actualNumeric=fits(p,q.budget,now);
    const contract=ownerOK&&ticketOK&&fresh&&revOK&&deadlineOK&&actualNumeric;
    if(atPrep){counts.naiveAccepted++;if(!contract)counts.naiveContractViolations++;
      if(!ownerOK||!ticketOK||!fresh||!actualNumeric||now<prep)counts.naivePhysicalOrFreshnessViolations++;}
    if(prepared&&ownerOK&&ticketOK&&fresh&&deadlineOK&&!revOK)counts.missingRevisionViolations++;
    if(prepared&&ownerOK&&ticketOK&&fresh&&revOK&&!deadlineOK)counts.missingDeadlineViolations++;
    if(prepared&&ticketOK&&fresh&&revOK&&deadlineOK&&!ownerOK)counts.missingOwnerViolations++;
    if(prepared&&ownerOK&&fresh&&revOK&&deadlineOK&&!ticketOK)counts.missingTicketViolations++;
    if(prepared&&!guard)counts.rejectedAfterPrepare++;
    if(guard){
      counts.committed++;if(event==="advance")counts.ordinaryAdvance++;
      if(!contract)counts.guardViolations++;
      // Independent constant-axis extreme truth, using original quaternion Euler angle.
      const H=h*1e-6, T=(now-t)*1e-6;
      for(const eSign of [-1,1])for(const aSign of [-1,1]){
        const angle=(rate+eSign*Math.max(origE,curE))*T+aSign*30*T*T/2;
        const err=Math.abs(angle-2*Math.atan(rate*H/2));
        assert(err<=bound(p,current,horizon)+1e-12,"horizon bound");
        counts.truthChecks++;
      }
    }
    byEvent[event]=(byEvent[event]||0)+(guard?1:0);
  }
  assert(counts.guardViolations===0&&counts.committed>0&&counts.ordinaryAdvance>0,"guard");
  for(const k of ["missingRevisionViolations","missingDeadlineViolations","missingOwnerViolations","missingTicketViolations"])assert(counts[k]>0,k);
  // Binding counterexample: issued e=1, h=10ms; substitute a smaller issued budget.
  // Old addedBound is retained, so the error cannot be shrunk merely by changing e
  // unless the prediction payload is ALSO altered. A single private immutable
  // envelope is required; this is integrity within trusted code, not cryptography.
  const real={ticket:[1,1,1,100000],target:110000,rate:0,added:.0101,issued:{e:1,A:0,allowed:.02,reserve:.0001,age:20000}};
  const loose={e:0,A:0,allowed:.005,reserve:.0001,age:20000};
  assert(!fits(real,loose,110000),"real issue budget");
  assert(!fits({...real,issued:loose},loose,110000),"added bound still protects");
  assert(fits({...real,issued:loose,added:.0001},loose,110000),"joint substitution counterexample");
  return {counts,byEvent};
}
console.log(JSON.stringify(run(),null,2));
