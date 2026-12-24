'use strict';
function runGyroBracketExperiment(){
  'use strict';
  // Host-only reference: no extrapolation; a failed plan returns no segments.
  // Samples use microseconds and rad/s. Epoch belongs to the whole immutable window.
  function plan(samples,epoch,expectedEpoch,start,end,maxGap=7500){
    const fail=reason=>({reason,segments:[]});
    if(epoch!==expectedEpoch||!epoch)return fail('epoch');
    if(!Number.isSafeInteger(start)||!Number.isSafeInteger(end)||start<=0||end<start||
      !Number.isSafeInteger(maxGap)||maxGap<=0||maxGap>20000)return fail('time');
    if(samples.length<2||samples.length>16)return fail('count');
    for(let i=0;i<samples.length;i++){
      const s=samples[i];
      if(!Number.isSafeInteger(s.t)||s.t<=0||s.w.length!==3||!s.w.every(Number.isFinite)||
         (i&&s.t<=samples[i-1].t))return fail('sample');
    }
    if(start<samples[0].t)return fail('stale');
    if(end>samples[samples.length-1].t)return fail('wait');
    const segments=[];
    for(let i=0;i<samples.length-1;i++){
      const a=samples[i],b=samples[i+1],lo=Math.max(start,a.t),hi=Math.min(end,b.t);
      if(hi<=lo)continue;
      const gap=b.t-a.t;
      if(gap>maxGap)return fail('gap');
      const alpha=((lo-a.t)+(hi-a.t))/(2*gap);
      const w=a.w.map((v,j)=>v+(b.w[j]-v)*alpha);
      if(!w.every(Number.isFinite))return fail('sample');
      segments.push({lo,hi,w});
    }
    if(segments.reduce((n,s)=>n+s.hi-s.lo,0)!==end-start)return fail('coverage');
    return {reason:'ok',segments};
  }
  let checks=0;
  function check(v,msg){checks++;if(!v)throw Error(msg);}
  const integrate=p=>p.segments.reduce((v,s)=>v.map((x,j)=>x+s.w[j]*(s.hi-s.lo)*1e-6),[0,0,0]);
  let state=0x103cafe;
  const rnd=()=>{state=(Math.imul(state,1664525)+1013904223)>>>0;return state/4294967296;};
  const base=2**42;
  let worstIntegral=0,worstSplit=0,maxSegments=0;
  for(let k=0;k<5000;k++){
    const origin=[0,0,0].map(()=>12*(rnd()-.5));
    const slope=[0,0,0].map(()=>80*(rnd()-.5));
    const times=[base];for(let i=1;i<16;i++)times.push(times[i-1]+4000+Math.floor(rnd()*2001));
    const samples=times.map(t=>({t,w:origin.map((v,j)=>v+slope[j]*(t-base)*1e-6)}));
    const start=base+Math.floor(rnd()*25000);
    const end=start+1+Math.floor(rnd()*(times[15]-start));
    const cut=start+Math.floor(rnd()*(end-start+1));
    const full=plan(samples,7,7,start,end),left=plan(samples,7,7,start,cut),right=plan(samples,7,7,cut,end);
    check(full.reason==='ok'&&left.reason==='ok'&&right.reason==='ok','valid plan');
    const a=(start-base)*1e-6,b=(end-base)*1e-6;
    const truth=origin.map((v,j)=>v*(b-a)+.5*slope[j]*(b*b-a*a));
    const f=integrate(full),l=integrate(left),r=integrate(right);
    for(let j=0;j<3;j++){
      worstIntegral=Math.max(worstIntegral,Math.abs(f[j]-truth[j]));
      worstSplit=Math.max(worstSplit,Math.abs(f[j]-l[j]-r[j]));
      check(Math.abs(f[j]-truth[j])<1e-12,'linear rate integral');
      check(Math.abs(f[j]-l[j]-r[j])<1e-12,'split consistency of integrated components');
    }
    maxSegments=Math.max(maxSegments,full.segments.length);
  }
  const s=Array.from({length:16},(_,i)=>({t:base+i*5000,w:[1,2,3]}));
  function expect(p,reason){check(p.reason===reason,'reason '+reason);check(!p.segments.length,'no partial plan');}
  expect(plan(s,1,2,base,base+5000),'epoch');
  expect(plan(s,1,1,base-1,base+5000),'stale');
  expect(plan(s,1,1,base,base+75001),'wait');
  expect(plan(s,1,1,base+1,base),'time');
  expect(plan(s,1,1,base,base+1,20001),'time');
  expect(plan(s.slice(0,1),1,1,base,base+1),'count');
  expect(plan([...s,s[15]],1,1,base,base+1),'count');
  expect(plan(s.filter((_,i)=>i!==8),1,1,base,base+60000),'gap');
  expect(plan(s.map((v,i)=>i===3?{...v,t:s[2].t}:v),1,1,base,base+5000),'sample');
  expect(plan(s.map((v,i)=>i===2?{...v,w:[NaN,0,0]}:v),1,1,base,base+5000),'sample');
  check(plan(s,1,1,base+75000,base+75000).reason==='ok','exact newest');
  check(plan(s,1,1,base,base+75000).segments.length===15,'full ring');
  check(plan(s.filter((_,i)=>i!==8),1,1,base,base+30000).reason==='ok','gap outside range');
  // Camera phases within one ideal 5ms gyro period. Single-axis 300 deg/s.
  let floorMax=0,nearestMax=0,floorSq=0,nearestSq=0;
  for(let phase=0;phase<5000;phase++){
    const floor=300*phase*1e-6,nearest=300*Math.min(phase,5000-phase)*1e-6;
    floorMax=Math.max(floorMax,floor);nearestMax=Math.max(nearestMax,nearest);
    floorSq+=floor*floor;nearestSq+=nearest*nearest;
    const p=plan(s,1,1,base,base+phase);
    check(p.reason==='ok'&&Math.abs(integrate(p)[0]-phase*1e-6)<1e-12,'exact camera phase');
  }
  return {checks,linearCases:5000,phaseCases:5000,maxSegments,worstIntegral,worstSplit,floorMax,nearestMax,floorRms:Math.sqrt(floorSq/5000),nearestRms:Math.sqrt(nearestSq/5000)};
}
console.log(JSON.stringify(runGyroBracketExperiment(),null,2));
