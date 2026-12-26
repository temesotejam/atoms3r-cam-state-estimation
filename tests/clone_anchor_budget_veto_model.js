// Research 146: 3D anchor budget and externally injected three-state visual veto; not firmware.
// Run: node tests/clone_anchor_budget_veto_model.js
// Quaternion and sensor model adapted from research 143; changed motion at 24..26,44..46s.
function run146(){
 const dt=.005, steps=12000,seeds=8,D=180/Math.PI,sv=.25/D;
 const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),sc=(a,k)=>a.map(v=>v*k),norm=a=>Math.hypot(...a),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const id=()=>[1,0,0,0],inv=q=>[q[0],-q[1],-q[2],-q[3]],mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const unit=q=>sc(q,1/norm(q)),exp=v=>{const n=norm(v);return n<1e-12?unit([1,...sc(v,.5)]):[Math.cos(n/2),...sc(v,Math.sin(n/2)/n)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=sc(q,-1);const v=q.slice(1),n=norm(v);return n<1e-12?sc(v,2):sc(v,2*Math.atan2(n,q[0])/n)};
 const rot=(q,v)=>mul(mul(q,[0,...v]),inv(q)).slice(1),clamp=(v,m)=>norm(v)>m?sc(v,m/norm(v)):v;
 const gravity=q=>rot(inv(q),[0,0,1]),tilt=(a,b)=>Math.acos(Math.max(-1,Math.min(1,dot(gravity(a),gravity(b)))))*D;
 function align(q,u){const v=gravity(q),axis=cross(u,v),n=norm(axis);if(n<1e-9)return dot(u,v)>0?q:null;return unit(mul(q,exp(sc(axis,Math.atan2(n,dot(u,v))/n))))}
 function rng(seed){let s=seed>>>0;return ()=>{let z=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;z+=((s>>>0)+.5)/4294967296}return z}}
 const scenarios=["clean","rampMotion","rampFalseLow","rampUnknown","rampStale","rampOutage","initial30","recoveryFalseMotion"], modes=["anchor","expiryCandidate","expiryVeto","expiryTrusted"];
 let checks=0;const check=(x)=>{if(!x)throw Error("check "+checks);checks++};
 const permit=(mode,candidate,trusted,kind,age)=>candidate&&(mode==="expiryCandidate"||(kind==="low"&&age>=0&&age<=.15&&(mode==="expiryVeto"||mode==="expiryTrusted"&&trusted)));
 for(const m of modes.slice(1))for(const candidate of [false,true])for(const trusted of [false,true])for(const kind of ["low","motion","unknown"])for(const age of [-.01,0,.15,.151,.4]){
   const p=permit(m,candidate,trusted,kind,age);
   if(!candidate||m!=="expiryCandidate"&&(kind!=="low"||age<0||age>.15)||m==="expiryTrusted"&&!trusted)check(!p);
   else check(p);
 }
 const result={};
 for(const s of scenarios)for(const mode of modes){
  const a={sq:0,window:0,post:0,finalTilt:0,invalid:0,gravity:0,falseReset:0,trueReset:0,resetTilt:0,budgetViolation:0,valid:0,miss:0};
  const ramp=s.startsWith("ramp")||s==="recoveryFalseMotion";
  for(let seed=1;seed<=seeds;seed++){
   const imu=rng(seed),vis=rng(seed^0x9e3779b9),an=rng(seed^0x85ebca6b),sample=(r,k)=>[k*r(),k*r(),k*r()];
   let b=sample(imu,.012),bh=[0,0,0],ba=[0,0,0],truth=id(),q=s==="initial30"?exp([30/D,0,0]):id(),qa=q,delta=id(),da=id(),ref=null,pending=null,lastVision=0,budget=s==="initial30"?8.01:1;
   for(let k=1;k<=steps;k++){
    const t=k*dt,stop=(t>=24&&t<=26)||(t>=44&&t<=46);
    const rate=stop?[0,0,0]:[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
    const g=[];for(let j=0;j<3;j++){b[j]+=.00031622776601683794*Math.sqrt(dt)*imu();g[j]=rate[j]+b[j]+.015*imu()}
    truth=unit(mul(truth,exp(sc(rate,dt))));
    const h=ramp?.25*Math.max(0,Math.min(1,(t-10)/10,(40-t)/10)):0,acc=add(rot(inv(truth),[h,0,1]),sample(an,.015));
    const w=sub(g,bh),wa=sub(g,ba),dq=exp(sc(w,dt)),dqa=exp(sc(wa,dt));
    q=unit(mul(q,dq));qa=unit(mul(qa,dqa));delta=unit(mul(delta,dq));da=unit(mul(da,dqa));
    budget=Math.min(100,budget+dt*(t-lastVision<=.25?.33:.58));
    const n=norm(acc),ok=n>=.9&&n<=1.1,u=sc(acc,1/n);
    // External reset proposal at 25 s (untrusted, during acceleration) and 45 s (trusted).
    // Visual evidence is injected, not computed from images. Times refer to window end.
    const candidate=(ramp&&k===5000)||k===9000,trusted=k===9000;
    const kind=k===9000?(s==="recoveryFalseMotion"?"motion":"low"):s==="rampFalseLow"||s==="rampStale"?"low":s==="rampUnknown"||s==="rampOutage"?"unknown":"motion";
    const age=k===5000&&s==="rampStale"?.4:.05;
    if(mode!=="anchor"&&ok&&permit(mode,candidate,trusted,kind,age)){
     const next=align(qa,u);
     if(next){qa=next;budget=1;const e=tilt(truth,qa);a.resetTilt=Math.max(a.resetTilt,e);if(trusted)a.trueReset++;else a.falseReset++;}
    }
    const valid=mode==="anchor"||budget<=8;
    if(valid){a.valid++;if(mode!=="anchor"&&tilt(truth,qa)>budget)a.budgetViolation++}else a.invalid++;
    if(ok&&valid&&dot(u,gravity(qa))>=Math.cos(10/D)){
      const e=cross(u,gravity(q));q=unit(mul(q,exp(sc(e,1.5*dt))));bh=clamp(sub(bh,sc(e,.08*dt)),.2);a.gravity++;
    }
    if(k%20===0){
      check(pending===null);const obs=mul(truth,exp(sample(vis,sv/Math.sqrt(2))));
      if(ref)pending={due:k+2,r:log(mul(inv(mul(inv(ref),obs)),delta)),ra:log(mul(inv(mul(inv(ref),obs)),da)),drop:s==="rampOutage"&&t>=10&&t<=40};
      ref=obs;delta=id();da=id();
    }
    if(pending&&pending.due===k){
     const gain=(1-Math.exp(-.1/8))/.1;
     if(pending.drop)a.miss++;
     else{if(norm(pending.r)<=5/D)bh=clamp(add(bh,sc(pending.r,gain)),.2);if(norm(pending.ra)<=5/D){ba=clamp(add(ba,sc(pending.ra,gain)),.2);lastVision=t}}
     pending=null;
    }
    const e=norm(log(mul(inv(truth),q)))*D;a.sq+=e*e;
    if(k>4000&&k<=6000)a.window+=e*e;if(k>9000)a.post+=e*e;if(k===steps)a.finalTilt+=tilt(truth,q)**2;
    if(k%200===0)check(Number.isFinite(e)&&Math.abs(norm(q)-1)<1e-10&&Math.abs(norm(qa)-1)<1e-10&&norm(bh)<=.20000001);
   }
  }
  check(a.valid+a.invalid===steps*seeds);
  result[s+"_"+mode]={rmse:Math.sqrt(a.sq/(steps*seeds)),window:Math.sqrt(a.window/(2000*seeds)),post:Math.sqrt(a.post/(3000*seeds)),finalTilt:Math.sqrt(a.finalTilt/seeds),invalid:a.invalid/(steps*seeds),gravity:a.gravity,falseReset:a.falseReset,trueReset:a.trueReset,maxResetTilt:a.resetTilt,budgetViolation:a.budgetViolation,valid:a.valid,miss:a.miss};
 }
 check(result.rampMotion_expiryCandidate.falseReset===seeds);check(result.rampMotion_expiryVeto.falseReset===0);check(result.rampFalseLow_expiryVeto.falseReset===seeds);check(result.rampFalseLow_expiryTrusted.falseReset===0);check(result.rampUnknown_expiryVeto.falseReset===0);check(result.rampStale_expiryVeto.falseReset===0);check(result.recoveryFalseMotion_expiryTrusted.trueReset===0);check(result.initial30_expiryTrusted.trueReset===seeds);
 return {checks,steps:steps*seeds*scenarios.length*modes.length,result};
}
console.log(JSON.stringify(run146(),null,2));
