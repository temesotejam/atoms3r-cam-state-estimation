// #265 independent-seed scalar isolation. Run: node tests/gyro_gravity_reacquisition_scalar.js
function experiment(){
 const N=256,hz=200,steps=600,dt=1/hz,rad=Math.PI/180,deg=1/rad,R=.004**2,P0=.03**2,q=.001**2*dt,gate=3.841458821,cap=rad,floor=(3*rad)**2;
 const rows=[];let trajectories=0,propagations=0,updates=0,maxRescue=0;
 function rand(seed){let s=seed>>>0;const u=()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296};return()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());}
 function simulate(sd,scenario,mode,trial){
  const g=rand((0xd29a7f41^Math.imul(trial+1,0x85ebca6b))>>>0);
  const truth=sd*g();let x=0,p=P0,streak=0,rescues=0,contaminatedAccepted=0,contaminated=0,normPassed=0,peakDuring=0,firstRecovery=null,initial=Math.abs(truth);
  for(let k=1;k<=steps;k++){
   const gyro=.001/Math.sqrt(dt)*g();x+=gyro*dt;p+=q;propagations++;
   if(k%20)continue;updates++;const t=k*dt;
   let active=scenario!=="clean"&&t>=.5&&(scenario==="equalNorm5"||t<=1.5);
   const angleNoise=.004*g(),scale=1+.002*g();let a=Math.sin(truth),b=Math.cos(truth);
   if(active){if(scenario==="equalNorm5"){a=Math.sin(truth+5*rad);b=Math.cos(truth+5*rad);}else a+=scenario==="horizontal035"?.35:.12;}
   const z=Math.atan2(a,b)+angleNoise,n=Math.hypot(a,b)*scale,innovation=z-x,nis=innovation**2/(p+R),quality=Math.abs(n-1)<=.03;
   let accept=false,rescue=false,prior=p,r=R;
   if(!quality)streak=0;
   else if(mode==="normOnly"||nis<=gate){accept=true;streak=0;}
   else{streak=Math.min(255,streak+1);if(mode==="reacquire"&&streak>=3&&Math.abs(gyro)<=.05){prior=Math.max(p,floor);r=Math.max(R,prior*(Math.abs(innovation)/cap-1));accept=true;rescue=true;}}
   if(active){contaminated++;normPassed+=+quality;contaminatedAccepted+=+accept;}
   if(accept){let gain=prior/(prior+r),dx=gain*innovation;x+=dx;p=(1-gain)**2*prior+gain**2*r;if(rescue){rescues++;maxRescue=Math.max(maxRescue,Math.abs(dx));if(Math.abs(dx)>cap+1e-12)throw Error("rescue cap");}}
   if(!(p>0&&Number.isFinite(p)&&Number.isFinite(x)))throw Error("invalid state");
   if(initial>2*rad&&firstRecovery===null&&Math.abs(x-truth)<=.5*rad)firstRecovery=t;
   if(active)peakDuring=Math.max(peakDuring,Math.abs(x-truth));
  }
  trajectories++;return {final:Math.abs(x-truth)*deg,peakDuring:peakDuring*deg,initial:initial*deg,firstRecovery,rescues,contaminatedAccepted,contaminated,normPassed,nees:(x-truth)**2/p};
 }
 const mean=a=>a.reduce((s,x)=>s+x,0)/a.length,rmse=a=>Math.sqrt(mean(a.map(x=>x*x))),pct=(a,p)=>a.slice().sort((x,y)=>x-y)[Math.ceil(a.length*p)-1];
 for(const sd of [.03,.06,.10])for(const scenario of ["clean","horizontal035","horizontal012","equalNorm5"])for(const mode of ["hard","normOnly","reacquire"]){
  const a=Array.from({length:N},(_,i)=>simulate(sd,scenario,mode,i)),f=a.map(x=>x.final),eligible=a.filter(x=>x.initial>2),recovered=eligible.filter(x=>x.firstRecovery!==null);
  rows.push({sd,scenario,mode,rmse:rmse(f),p95:pct(f,.95),p99:pct(f,.99),peakDuringP95:pct(a.map(x=>x.peakDuring),.95),eligible:eligible.length,recovered:recovered.length,recoveryMedian:recovered.length?pct(recovered.map(x=>x.firstRecovery),.5):null,rescues:a.reduce((s,x)=>s+x.rescues,0),contaminatedAccepted:a.reduce((s,x)=>s+x.contaminatedAccepted,0),contaminated:a.reduce((s,x)=>s+x.contaminated,0),normPassed:a.reduce((s,x)=>s+x.normPassed,0),meanNEES:mean(a.map(x=>x.nees))});
 }
 if(rows.length!==36||trajectories!==36*N||updates!==trajectories*30||propagations!==trajectories*steps)throw Error("accounting");
 if(rows.some(x=>!Number.isFinite(x.rmse)||x.contaminatedAccepted>x.normPassed||x.normPassed>x.contaminated))throw Error("metrics");
 const a=5*rad,aliasNorm=Math.hypot(Math.sin(a),Math.cos(a)),aliasForce=2*Math.sin(a/2);
 if(Math.abs(aliasNorm-1)>1e-14)throw Error("alias");
 return {N,trajectories,propagations,updates,maxRescueDeg:maxRescue*deg,aliasForce,rows};
}
const result=experiment();if(JSON.stringify(result)!==JSON.stringify(experiment()))throw Error('not reproducible');console.log(JSON.stringify(result,null,2));
