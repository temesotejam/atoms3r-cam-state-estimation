// #271 boot initialization and provenance; node tests/gyro_gravity_boot_init.js
function experiment(){
 const N=512,rad=Math.PI/180,dt=.005,R=.004**2,Q=1e-6*dt,gate=3.841458821;
 const arms=["hard","auto","explicit","explicit_floor"];
 let checks=0,steps=0,bootSamples=0;
 const ck=(b,m)=>{checks++;if(!b)throw Error(m)};
 function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296}}
 function run(scenario,signal,arm,i){
  const u=rng(0x5af33f92^Math.imul(i+1,0x9e3779b9));
  const g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
  const truth=.06*g(),bias=.2*rad*g(),bootDirty=scenario!=="clean",delta=bootDirty?5*rad:0;
  let mx=0,mz=0,m2=0,gyroMax=0,normOk=true;
  // 2s at 100 Hz. Constant direction bias + independent Cartesian noise.
  for(let j=1;j<=200;j++){
   const a=Math.sin(truth+delta+bias)+.004*g(),b=Math.cos(truth+delta+bias)+.004*g();
   const w=.001*g(),dx=a-mx,dz=b-mz;
   mx+=dx/j;mz+=dz/j;m2+=dx*(a-mx)+dz*(b-mz);
   gyroMax=Math.max(gyroMax,Math.abs(w));normOk&&=Math.abs(Math.hypot(a,b)-1)<=.1;
   bootSamples++;
  }
  const quality=normOk&&Math.sqrt(m2/199)<=.02&&gyroMax<=3*rad;
  const certified=signal==="always"||(signal==="correct"&&!bootDirty);
  const initialized=quality&&(arm==="auto"||((arm==="explicit"||arm==="explicit_floor")&&certified));
  const trusted=initialized&&arm!=="auto"&&certified;
  let x=initialized?Math.atan2(mx,mz):0,p=initialized?(arm==="explicit_floor"?(.5*rad)**2:.004**2/200):.03**2;
  const initial=Math.abs(x-truth)/rad,initialNees=(x-truth)**2/p;
  let peak=initial,accept=0,dirtyAccept=0,reject=0;
  ck(!trusted||certified,"explicit permission");
  if(arm==="hard"||signal==="absent"&&arm.startsWith("explicit"))ck(!initialized&&!trusted,"no implicit reset");
  for(let k=1;k<=800;k++){
   x+=.001*Math.sqrt(dt)*g();p+=Q;steps++;
   if(k%20===0){
    const dirty=scenario==="persistent";
    const z=truth+(dirty?5*rad:0)+bias+.004*g(),e=z-x;
    if(e*e/(p+R)<=gate){
     const K=p/(p+R);x+=K*e;p=(1-K)**2*p+K*K*R;accept++;dirtyAccept+=+dirty;
    }else reject++;
   }
   peak=Math.max(peak,Math.abs(x-truth)/rad);
   ck(Number.isFinite(x)&&p>0&&Number.isFinite(p),"finite");
  }
  return {initial,initialNees,final:Math.abs(x-truth)/rad,peak,initialized:+initialized,trusted:+trusted,wrongTrust:+(trusted&&bootDirty),quality:+quality,accept,dirtyAccept,reject};
 }
 const pct=(a,p)=>a.sort((x,y)=>x-y)[Math.ceil(a.length*p)-1],rows=[];
 for(const scenario of ["clean","clears","persistent"])for(const signal of ["absent","correct","always"])for(const arm of arms){
  const a=Array.from({length:N},(_,i)=>run(scenario,signal,arm,i));
  const row={scenario,signal,arm,initialRmse:Math.sqrt(a.reduce((s,x)=>s+x.initial**2,0)/N),initialNees:a.reduce((s,x)=>s+x.initialNees,0)/N,finalRmse:Math.sqrt(a.reduce((s,x)=>s+x.final**2,0)/N),peak95:pct(a.map(x=>x.peak),.95),final99:pct(a.map(x=>x.final),.99)};
  for(const key of ["initialized","trusted","wrongTrust","quality","accept","dirtyAccept","reject"])row[key]=a.reduce((s,x)=>s+x[key],0);
  rows.push(row);
 }
 ck(rows.length===36&&steps===36*N*800&&bootSamples===36*N*200,"counts");
 ck(rows.filter(r=>r.signal==="absent"&&r.arm.startsWith("explicit")).every(r=>r.initialized===0&&r.trusted===0),"absent");
 ck(rows.filter(r=>r.scenario!=="clean"&&r.signal==="correct"&&r.arm.startsWith("explicit")).every(r=>r.initialized===0),"oracle reject");
 // Exact indistinguishability: acceleration equivalent to rotation, same measurements.
 const ang=5*rad,a=[Math.sin(ang),Math.cos(ang)],b=[0+a[0],1+(a[1]-1)];
 ck(Math.hypot(a[0]-b[0],a[1]-b[1])<1e-15&&Math.abs(Math.hypot(...b)-1)<1e-15,"equal observations");
 return {N,checks,steps,bootSamples,rows};
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
