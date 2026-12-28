// Research 171: independent deterministic single-axis endpoint-rate model.
function experiment(){
  // All angular quantities here are deg/s or deg, single axis, times in us.
  // Model assumes exact base pose and exact endpoint bias; does not model replay pose error.
  let checks=0;
  const check=(v)=>{checks++;if(!v)throw Error("assertion "+checks);};
  const fresh=(observed,t,maxAge)=>observed>0&&observed<=t&&maxAge>0&&t-observed<=maxAge;
  function snapshot(p,s,now,maxAge,maxTempAge){
    if(!p.valid||p.axes!==3||p.quality>1||s.broken||p.epoch!==s.epoch||
       p.revision!==s.revision||p.generation!==s.generation||p.t!==s.t||
       !p.t||now<p.t||!maxAge||now-p.t>maxAge||
       !fresh(s.observed,p.t,maxTempAge)||!fresh(s.observed,now,maxTempAge)||
       ![p.q,s.raw,s.thermal,s.residual].every(Number.isFinite))return null;
    const rate=s.raw-s.thermal-s.residual;
    return Number.isFinite(rate)?{q:p.q,rate,t:p.t,epoch:p.epoch,revision:p.revision,generation:p.generation}:null;
  }
  let n=0,sq=[0,0,0],max=[0,0,0],byAge={};
  for(const T of [2500,5000])for(const h of [2500,5000,7500,10000])
  for(const w of [-300,0,300])for(const a of [-10000,-2000,0,2000,10000])
  for(const db of [-20,0,20])for(const residual of [-3,0,3]){
    const t=100000, b0=5,b1=b0+db, dt=T*1e-6, age=h*1e-6;
    const raw0=w-a*dt+b0+residual, raw1=w+b1+residual;
    const p={valid:true,axes:3,quality:1,epoch:1,revision:2,generation:3,t,q:0};
    const s={...p,observed:t,raw:raw1,thermal:b1,residual,broken:false};
    const v=snapshot(p,s,t+h,10000,20000);check(v!==null);check(Math.abs(v.rate-w)<1e-9);
    const midpoint=(raw0+raw1)/2-b0-residual;
    const leftCorrection=raw1-b0-residual;
    const truth=w*age+.5*a*age*age;
    const es=[midpoint,leftCorrection,v.rate].map(r=>Math.abs(r*age-truth));
    // Relative to endpoint extrapolation: midpoint can add |a|T/2+|db|/2 rate error.
    check(Math.abs(midpoint-v.rate)<=Math.abs(a)*dt/2+Math.abs(db)/2+1e-9);
    check(es[2]<=.5*Math.abs(a)*age*age+1e-9);
    check(es[0]<=.5*Math.abs(a)*age*age+(Math.abs(a)*dt/2+Math.abs(db)/2)*age+1e-9);
    check(es[1]<=.5*Math.abs(a)*age*age+Math.abs(db)*age+1e-9);
    const k=byAge[h]||(byAge[h]={n:0,sq:[0,0,0],max:[0,0,0]});
    n++;k.n++;
    es.forEach((e,i)=>{sq[i]+=e*e;max[i]=Math.max(max[i],e);k.sq[i]+=e*e;k.max[i]=Math.max(k.max[i],e);});
  }
  // Cross product of mismatch and quality conditions; explicit oracle.
  let gates=0,accepted=0;
  for(const epoch of [1,2])for(const revision of [2,3])for(const generation of [3,4])
  for(const offset of [-2500,0,2500])for(const axes of [0,1,3])
  for(const quality of [0,1,2,3])for(const observed of [0,79999,95000,100000,100001])
  for(const broken of [false,true])for(const age of [-1,0,5000,10001]){
    const t=100000,p={valid:true,axes,quality,epoch:1,revision:2,generation:3,t,q:0};
    const s={epoch,revision,generation,t:t+offset,observed,raw:20,thermal:5,residual:2,broken};
    const out=snapshot(p,s,t+age,10000,20000);
    const oracle=epoch===1&&revision===2&&generation===3&&offset===0&&axes===3&&quality<=1&&
      (observed===95000||observed===100000)&&!broken&&(age===0||age===5000);
    check(Boolean(out)===oracle);gates++;if(out)accepted++;
  }
  // Fresh-at-sample does not imply fresh-at-target.
  const p={valid:true,axes:3,quality:1,epoch:1,revision:2,generation:3,t:100000,q:0};
  const s={...p,observed:80000,raw:20,thermal:5,residual:2,broken:false};
  check(snapshot(p,s,100000,10000,20000)!==null);
  check(snapshot(p,s,100001,10000,20000)===null);
  check(snapshot(p,{...s,raw:NaN},100000,10000,20000)===null);
  return {n,gates,accepted,checks,rmse:sq.map(x=>Math.sqrt(x/n)),max,byAge:Object.fromEntries(Object.entries(byAge).map(([k,v])=>[k,{n:v.n,rmse:v.sq.map(x=>Math.sqrt(x/v.n)),max:v.max}]))};
}
console.log(JSON.stringify(experiment(),null,2));
