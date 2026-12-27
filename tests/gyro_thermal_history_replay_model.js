"use strict";
// Deterministic synthetic discrete replay experiment; no hardware or C++ execution.
function run(){
  let seed=0x156acafe,checks=0;
  const rand=()=>{seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;return (seed>>>0)/4294967296;};
  const check=(v,m)=>{checks++;if(!v)throw Error(m);};
  const add=(a,b)=>a.map((v,i)=>v+b[i]), sub=(a,b)=>a.map((v,i)=>v-b[i]),scale=(a,s)=>a.map(v=>v*s);
  const norm=a=>Math.hypot(...a), deg=180/Math.PI;
  const mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
  const exp=v=>{const n=norm(v);return [Math.cos(n/2),...scale(v,n?Math.sin(n/2)/n:.5)];};
  const dist=(a,b)=>{const q=mul([a[0],-a[1],-a[2],-a[3]],b);return 2*Math.atan2(norm(q.slice(1)),Math.abs(q[0]));};
  const step=(q,v)=>{const p=mul(q,exp(v));return scale(p,1/norm(p));};
  const vec=s=>Array.from({length:3},()=>s*(2*rand()-1));
  // Temperature coefficient in rad/s/K. Synthetic axes, not a measured unit.
  const k=scale([.02,-.01,.015],1/deg);
  const rows=[];
  for(const hz of [200,400,1000])for(const jump of [.05,5]){
    const dt=1/hz;let maxExact=0,linear2=0,latest2=0,maxLinear=0,maxLatest=0;
    for(let j=0;j<400;j++){
      const n=15,edge=1+Math.floor(rand()*(n-1)),start=rand()*dt,end=(n-1+rand())*dt;
      const r=vec(.05),raw=Array.from({length:n+1},()=>vec(8));
      const temps=Array.from({length:n+1},(_,i)=>i<edge?0:jump),thermal=temps.map(t=>scale(k,t));
      let q=[1,0,0,0],oracle=q,linear=q,latest=q,bl=0,bc=0;
      for(let i=0;i<n;i++){
        const lo=Math.max(start,i*dt),hi=Math.min(end,(i+1)*dt);if(hi<=lo)continue;
        const a=(lo-i*dt)/dt,b=(hi-i*dt)/dt,h=hi-lo,alpha=(a+b)/2;
        const w=add(scale(raw[i],1-alpha),scale(raw[i+1],alpha));
        const v=scale(sub(sub(w,thermal[i]),r),h);
        // Independent antiderivative of piecewise linear raw angular rate.
        const vi=sub(add(scale(raw[i],h),scale(sub(raw[i+1],raw[i]),dt*(b*b-a*a)/2)),scale(add(thermal[i],r),h));
        const tl=add(scale(thermal[i],1-alpha),scale(thermal[i+1],alpha));
        q=step(q,v);oracle=step(oracle,vi);
        linear=step(linear,scale(sub(sub(w,tl),r),h));
        latest=step(latest,scale(sub(sub(w,thermal[n]),r),h));
        bl+=norm(sub(tl,thermal[i]))*h;bc+=norm(sub(thermal[n],thermal[i]))*h;
      }
      const e=dist(q,oracle)*deg,l=dist(q,linear)*deg,c=dist(q,latest)*deg;
      check(e<1e-10,"interval integral");
      check(l<=bl*deg+1e-10,"linear bound");
      check(c<=bc*deg+1e-10,"latest bound");
      maxExact=Math.max(maxExact,e);linear2+=l*l;latest2+=c*c;maxLinear=Math.max(maxLinear,l);maxLatest=Math.max(maxLatest,c);
    }
    rows.push({hz,jump,maxExact,linearRmse:Math.sqrt(linear2/400),latestRmse:Math.sqrt(latest2/400),maxLinear,maxLatest});
  }
  // Rebase only for a calibration revision, not for normal temperature changes.
  for(let i=0;i<1000;i++){
    const old=vec(.2),next=vec(.2),res=vec(.1);
    check(norm(sub(add(old,res),add(next,add(res,sub(old,next)))))<1e-12,"rebase");
  }
  // Abstract all-or-nothing preflight for a local output, not the C++ owner.
  function preflight(s,e,start,end,epoch){
    if(s.length<2||start>end||start<s[0].t||end>s[s.length-1].t||e!==epoch)return "invalid";
    let stale=false;
    for(let i=0;i<s.length-1;i++){
      const a=s[i],b=s[i+1];
      if(Math.min(end,b.t)<=Math.max(start,a.t))continue;
      if(a.epoch!==epoch||b.epoch!==epoch||b.broken||b.t-a.t>20||!Number.isFinite(a.temp)||!Number.isFinite(b.temp))return "invalid";
      stale=stale||!a.fresh;
    }
    return stale?"degraded":"ok";
  }
  const samples=Array.from({length:16},(_,i)=>({t:i*5,epoch:7,temp:25,fresh:true,broken:false}));
  for(let i=1;i<15;i++){
    const mutate=(key,value)=>samples.map((s,j)=>j===i?{...s,[key]:value}:s);
    check(preflight(samples,7,0,75,7)==="ok","valid");
    check(preflight(mutate("epoch",8),7,0,75,7)==="invalid","epoch");
    check(preflight(mutate("broken",true),7,0,75,7)==="invalid","gap");
    check(preflight(mutate("temp",NaN),7,0,75,7)==="invalid","finite");
    check(preflight(mutate("fresh",false),7,0,75,7)==="degraded","stale");
  }
  check(preflight(samples,8,0,75,7)==="invalid","request epoch");
  check(preflight(samples,7,0,80,7)==="invalid","future");
  check(preflight(samples,7,-5,75,7)==="invalid","expired");
  return {rows,checks,cases:2400};
}
console.log(JSON.stringify(run(),null,2));
