// Research 137: synthetic 3D relative-rotation bias feedback; not production filter.
// Run: node tests/clone_long_bias_feedback_model.js
function run137(){
 const dt=.005, steps=12000, trials=16, rad=Math.PI/180;
 const add=(a,b)=>a.map((v,i)=>v+b[i]), sub=(a,b)=>a.map((v,i)=>v-b[i]), scale=(a,k)=>a.map(v=>v*k), norm=a=>Math.hypot(...a), cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const id=()=>[1,0,0,0], inv=q=>[q[0],-q[1],-q[2],-q[3]], mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const unit=q=>scale(q,1/norm(q)), exp=v=>{const n=norm(v);return n<1e-12?unit([1,...scale(v,.5)]):[Math.cos(n/2),...scale(v,Math.sin(n/2)/n)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=scale(q,-1);const v=q.slice(1),n=norm(v);return n<1e-12?scale(v,2):scale(v,2*Math.atan2(n,q[0])/n)};
 const rotate=(q,v)=>mul(mul(q,[0,...v]),inv(q)).slice(1);
 function rng(seed){let s=seed>>>0;const u=()=>{s=(Math.imul(1664525,s)+1013904223)>>>0;return (s+.5)/4294967296};return ()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u())}
 const clamp=(v,m)=>norm(v)>m?scale(v,m/norm(v)):v;
 const modes=[0,5,10,20], conditions=["clean","dropout"], sums={}; let checks=0;
 function check(v){if(!v)throw Error("check "+checks);checks++}
 for(const c of conditions)for(const hz of modes)sums[c+hz]={sq:0,final:0,bias:0,endDrop:0,accepted:0,rejected:0,missing:0};
 for(let seed=1;seed<=trials;seed++){
  const noise=rng(137000+seed), b0=[.012*noise(),.012*noise(),.012*noise()];
  const data=[]; let truth=id();
  for(let k=1;k<=steps;k++){
   const t=k*dt,w=[.65*Math.sin(.73*t)+.2,.5*Math.cos(.49*t),.7+.45*Math.sin(.31*t)], b=add(b0,[.003*Math.sin(.13*t),.003*Math.sin(.17*t+.2),.004*Math.sin(.11*t+.8)]);
   truth=unit(mul(truth,exp(scale(w,dt))));
   const gyro=add(add(w,b),[.015*noise(),.015*noise(),.015*noise()]);
   const g=rotate(inv(truth),[0,0,1]),acc=add(g,[.015*noise(),.015*noise(),.015*noise()]);
   data.push({truth,gyro,acc,b});
  }
  for(const c of conditions)for(const hz of modes){
   const visnoise=rng(37000+seed*31+hz), period=hz?200/hz:steps+1, T=period*dt;
   let q=id(), b=[0,0,0], delta=id(), anchor=id(), sq=0, endDrop=0, accepted=0,rejected=0,missing=0;
   for(let k=1;k<=steps;k++){
    const d=data[k-1], measured=scale(d.acc,1/norm(d.acc)), pred=rotate(inv(q),[0,0,1]), e=cross(measured,pred);
    const corrected=sub(d.gyro,b);
    q=unit(mul(q,exp(scale(add(corrected,scale(e,1.5)),dt))));
    if(hz)delta=unit(mul(delta,exp(scale(corrected,dt))));
    b=clamp(sub(b,scale(e,.08*dt)),.2);
    if(hz&&k%period===0){
     const truthDelta=mul(inv(anchor),d.truth);
     let v=mul(truthDelta,exp([.25*rad*visnoise(),.25*rad*visnoise(),.25*rad*visnoise()]));
     const t=k*dt, idx=k/period;
     if(c==="dropout"&&idx%37===0)v=mul(v,exp([20*rad,0,0]));
     if(c==="dropout"&&t>25&&t<=35)missing++;
     else {const r=log(mul(inv(v),delta));if(norm(r)>5*rad)rejected++;else{b=clamp(add(b,scale(r,(1-Math.exp(-T/8))/T)),.2);accepted++;}}
     anchor=d.truth;delta=id();
    }
    const err=norm(log(mul(inv(d.truth),q)))/rad;
    sq+=err*err;if(k===7000)endDrop=err;
    if(k%200===0)check(Number.isFinite(err)&&Math.abs(norm(q)-1)<1e-10&&norm(b)<=.20000001);
   }
   const s=sums[c+hz],d=data[steps-1];s.sq+=sq;s.final+=Math.pow(norm(log(mul(inv(d.truth),q)))/rad,2);s.bias+=Math.pow(norm(sub(b,d.b))/rad,2);s.endDrop+=endDrop*endDrop;s.accepted+=accepted;s.rejected+=rejected;s.missing+=missing;
   check(accepted+rejected+missing===(hz?60*hz:0));
  }
 }
 const results={};for(const [key,s] of Object.entries(sums))results[key]={trajectoryRMSEDeg:Math.sqrt(s.sq/(trials*steps)),finalRMSEDeg:Math.sqrt(s.final/trials),finalBiasRMSEDegS:Math.sqrt(s.bias/trials),at35sRMSEDeg:Math.sqrt(s.endDrop/trials),accepted:s.accepted,rejected:s.rejected,missing:s.missing};
 check(JSON.stringify(results.clean0)===JSON.stringify(results.dropout0));
 check(norm(log(mul(inv(exp([.1,.2,.3])),exp([.1,.2,.3]))))<1e-12);
 return {trials,steps,checks,results};
}
console.log(JSON.stringify(run137(), null, 2));
