// #267 FP64 scalar synthetic tri-state evidence age ablation; node tests/gyro_gravity_evidence_ttl.js
function experiment(){
 const N=256,rad=Math.PI/180,dt=.005,Q=1e-6*dt,R=.004**2,P0=.03**2,gate=3.841458821;
 const arms=["hard","rescue-only","tri","tri-soft","tri-strict","tri-latch"],scenarios=["clean","persistent","release"],rows=[];
 let trajectories=0,steps=0,updates=0,checks=0;
 function check(ok,msg){checks++;if(!ok)throw Error(msg)}
 function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296}}
 function run(sd,scenario,delay,mode,arm,i){
  const u=rng((0x27c6a913^Math.imul(i+1,0x85ebca6b))>>>0),v=rng((0x48281ea7^Math.imul(i+1,0x9e3779b9))>>>0);
  const g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
  const truth=sd*g(),burst=v()<.05;
  const packets=[];
  const dirty=j=>scenario!=="clean"&&j>=6&&(scenario==="persistent"||j<=25);
  for(let j=1;j<=50;j+=2){const w=v();let state=dirty(j)?"M":"S";if(mode==="noisy"){if(w<.2)continue;if(dirty(j)&&burst)state="S";}packets.push({src:j,arr:j+delay,state});}
  let idx=0,latest=null,confirm=0,x=0,p=P0,reject=0,age=0,dirtyN=0,dirtyAccept=0,dirtyRescue=0,cleanAccept=0,cleanN=0,peak=0,unknown=0,staleS=0,first=null,badUnflag=0;
  for(let k=1;k<=1000;k++){
   const gyro=.001/Math.sqrt(dt)*g();x+=gyro*dt;p+=Q;steps++;
   if(k%20)continue;
   updates++;const j=k/20,active=dirty(j),z=truth+(active?5*rad:0)+.004*g(),norm=1+.002*g(),e=z-x;
   while(idx<packets.length&&packets[idx].arr<=j){
    const q=packets[idx++];check(q.src<=j&&(!latest||q.src>latest.src),"causal order");
    confirm=q.state==="S"?(latest&&latest.state==="S"&&q.src-latest.src===2?Math.min(3,confirm+1):1):0;latest=q;
   }
   const expired=!latest||j-latest.src>3;
   const state=!latest||(expired&&arm!=="tri-latch")?"U":latest.state;
   if(expired&&arm!=="tri-latch")confirm=0;
   if(state==="U")unknown++;
   if(active&&state==="S"&&expired)staleS++;
   const veto=(arm.startsWith("tri")&&state==="M")||(arm==="tri-strict"&&state==="U");
   let accept=false,rescue=false,prior=p,r=R;
   if(!veto&&Math.abs(norm-1)<=.03){
    if(e*e/(p+R)<=gate){accept=true;reject=0;if(arm==="tri-soft"&&state==="U")r=16*R;}
    else{reject=Math.min(255,reject+1);
     if(arm!=="hard"&&state==="S"&&confirm>=3&&reject>=3&&Math.abs(gyro)<=.05){
      prior=Math.max(p,(3*rad)**2);r=Math.max(R,prior*(Math.abs(e)/rad-1));accept=true;rescue=true;
     }
    }
   }else reject=0;
   if(accept){const K=prior/(prior+r),dx=K*e;x+=dx;p=(1-K)**2*prior+K*K*r;if(rescue)check(Math.abs(dx)<=rad+1e-12&&state==="S"&&confirm>=3,"rescue");}
   if(arm.startsWith("tri")&&state==="M")check(!accept,"moving veto");
   if(arm==="tri-strict"&&state==="U")check(!accept,"unknown veto");
   if(arm!=="tri-latch"&&expired)check(state==="U"&&!rescue,"expiry");
   age=accept&&!rescue?0:Math.min(255,age+1);
   const err=Math.abs(x-truth)/rad;
   if(err>2&&age<3)badUnflag++;
   if(active){dirtyN++;dirtyAccept+=+accept;dirtyRescue+=+rescue;peak=Math.max(peak,err);}else{cleanN++;cleanAccept+=+accept;}
   if(scenario==="release"&&j>=26&&first===null&&err<=.5)first=(j-25)/10;
   check(Number.isFinite(x)&&p>0&&Number.isFinite(p),"state");
  }
  trajectories++;return {final:Math.abs(x-truth)/rad,peak,dirtyN,dirtyAccept,dirtyRescue,cleanN,cleanAccept,unknown,staleS,first,badUnflag};
 }
 const sum=(a,k)=>a.reduce((s,x)=>s+x[k],0),pct=(a,p)=>a.length?a.slice().sort((x,y)=>x-y)[Math.ceil(a.length*p)-1]:null;
 for(const sd of [.03,.06])for(const scenario of scenarios)for(const delay of [0,2,5])for(const mode of ["ideal","noisy"])for(const arm of arms){
  const a=Array.from({length:N},(_,i)=>run(sd,scenario,delay,mode,arm,i));
  rows.push({sd,scenario,delay,mode,arm,rmse:Math.sqrt(a.reduce((s,x)=>s+x.final**2,0)/N),p99:pct(a.map(x=>x.final),.99),peak95:pct(a.map(x=>x.peak),.95),dirtyAccept:sum(a,"dirtyAccept"),dirtyN:sum(a,"dirtyN"),dirtyRescue:sum(a,"dirtyRescue"),cleanAccept:sum(a,"cleanAccept"),cleanN:sum(a,"cleanN"),unknown:sum(a,"unknown"),staleS:sum(a,"staleS"),postRecovered:a.filter(x=>x.first!==null).length,postMedian:pct(a.filter(x=>x.first!==null).map(x=>x.first),.5),badUnflag:sum(a,"badUnflag")});
 }
 check(trajectories===2*3*3*2*6*N&&steps===trajectories*1000&&updates===trajectories*50,"counts");
 check(rows.filter(x=>x.arm==="tri-strict"&&x.delay===5).every(x=>x.cleanAccept===0&&x.dirtyAccept===0&&x.unknown===N*50),"always expired");
 check(rows.filter(x=>x.arm!=="tri-latch").every(x=>x.staleS===0),"no stale S");
 return {N,trajectories,steps,updates,checks,rows};
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
