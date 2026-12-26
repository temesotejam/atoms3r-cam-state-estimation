// Research 149: 3D anchor window integration, separate post-reset intercept, trajectory calibration.
// Synthetic JS double; node tests/clone_anchor_window_budget_model.js
// 147 helpers and trajectory reused from main 988312897320701eed619529143dc225beb624cc
function run149(){
 const dt=.005,steps=12000,D=180/Math.PI,sv=.25/D;
 const add=(a,b)=>a.map((v,i)=>v+b[i]),sub=(a,b)=>a.map((v,i)=>v-b[i]),sc=(a,k)=>a.map(v=>v*k),norm=a=>Math.hypot(...a),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const id=()=>[1,0,0,0],inv=q=>[q[0],-q[1],-q[2],-q[3]],mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const unit=q=>sc(q,1/norm(q)),exp=v=>{const n=norm(v);return n<1e-12?unit([1,...sc(v,.5)]):[Math.cos(n/2),...sc(v,Math.sin(n/2)/n)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=sc(q,-1);const v=q.slice(1),n=norm(v);return n<1e-12?sc(v,2):sc(v,2*Math.atan2(n,q[0])/n)};
 const rot=(q,v)=>mul(mul(q,[0,...v]),inv(q)).slice(1),clamp=(v,m)=>norm(v)>m?sc(v,m/norm(v)):v;
 const gravity=q=>rot(inv(q),[0,0,1]),tilt=(a,b)=>Math.acos(Math.max(-1,Math.min(1,dot(gravity(a),gravity(b)))))*D;
 function align(q,u){const v=gravity(q),axis=cross(u,v),n=norm(axis);if(n<1e-9)return dot(u,v)>0?q:null;return unit(mul(q,exp(sc(axis,Math.atan2(n,dot(u,v))/n))))}
 function rng(seed){let s=seed>>>0;return ()=>{let z=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;z+=((s>>>0)+.5)/4294967296}return z}}
 let checks=0,trialCount=0;
 function trial(seed,outage,stress){
  trialCount++;
  const imu=rng(seed),vis=rng(seed^0x9e3779b9),an=rng(seed^0x85ebca6b),sample=(r,k)=>[k*r(),k*r(),k*r()];
  let b=sample(imu,.012*(stress==="bias2"?2:1)),ba=[0,0,0],truth=id(),qa=id(),qw=id(),da=id(),ref=null,pending=null,lastVision=0,bs=1,bw=1,bc=1;
  let sum=[0,0,0],ss=0,count=0,noise=[0,0,0],reset=[null,null],accepted=[false,false];
  const E=[new Float64Array(steps),new Float64Array(steps)],B=Array.from({length:3},()=>new Float64Array(steps)),peak=[0,0,0];
  for(let k=1;k<=steps;k++){
   const t=k*dt,stop=(t>=24&&t<=26)||(t>=44&&t<=46),rate=stop?[0,0,0]:[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
   const g=[];for(let j=0;j<3;j++){b[j]+=.00031622776601683794*Math.sqrt(dt)*imu();g[j]=rate[j]+b[j]+.015*imu()}
   truth=unit(mul(truth,exp(sc(rate,dt))));
   const h=(outage?.25*Math.max(0,Math.min(1,(t-10)/10,(40-t)/10)):0)+(stress==="falseStatic"&&k>=8901&&k<=9000?.25:0);
   const x=sample(an,.015); noise=stress==="correlated"&&k>1?add(sc(noise,.95),sc(x,Math.sqrt(1-.95**2))):x;
   const acc=add(rot(inv(truth),[h,0,1]),noise);
   const dq=exp(sc(sub(g,ba),dt));qa=unit(mul(qa,dq));qw=k<=9000?qa:unit(mul(qw,dq));da=unit(mul(da,dq));
   const inc=dt*(t-lastVision<=.25?.33:.58);bs+=inc;bw+=inc;bc+=inc;
   if(k>=8901&&k<=9000){sum=add(sum,rot(qw,acc));ss+=dot(acc,acc);count++}
   if(k===9000){
    const n=norm(acc);
    if(n>=.9&&n<=1.1){const q=align(qa,sc(acc,1/n));if(q){qa=q;bs=1;accepted[0]=true;reset[0]=tilt(truth,qa)}}
    const mean=sc(sum,1/count),mag=norm(mean),sd=Math.sqrt(Math.max(0,ss/count-mag*mag));
    if(count===100&&mag>=.9&&mag<=1.1&&sd<=.04){const q=align(qw,rot(inv(qw),sc(mean,1/mag)));if(q){qw=q;bw=1;bc=.25;accepted[1]=true;reset[1]=tilt(truth,qw)}}
   }
   const e0=tilt(truth,qa),e1=tilt(truth,qw);E[0][k-1]=e0;E[1][k-1]=e1;
   B[0][k-1]=bs;B[1][k-1]=bw;B[2][k-1]=bc;
   peak[0]=Math.max(peak[0],e0/bs);peak[1]=Math.max(peak[1],e1/bw);peak[2]=Math.max(peak[2],e1/bc);
   if(k%20===0){
    if(pending!==null)throw Error("pending");
    const obs=mul(truth,exp(sample(vis,sv/Math.sqrt(2))));
    if(ref)pending={due:k+2,ra:log(mul(inv(mul(inv(ref),obs)),da)),drop:outage&&t>=10&&t<=40};
    ref=obs;da=id();
   }
   if(pending&&pending.due===k){const gain=(1-Math.exp(-.1/8))/.1;
    if(!pending.drop&&norm(pending.ra)<=5/D){ba=clamp(add(ba,sc(pending.ra,gain)),.2);lastVision=t}pending=null;
   }
   if(k%200===0){if(!Number.isFinite(e0+e1)||Math.abs(norm(qw)-1)>1e-10||Math.abs(norm(qa)-1)>1e-10||norm(ba)>.20000001||bc>bw+1e-9||k<9000&&Math.abs(e0-e1)>1e-9)throw Error("state");checks++}
  }
  return {E,B,peak,reset,accepted};
 }
 const group=(start,n,stress)=>Array.from({length:n},(_,i)=>[trial(start+i,false,stress),trial(start+i,true,stress)]);
 const cal=group(1001,40,"nominal");
 const rank=Math.ceil((cal.length+1)*.95);
 const factors=[0,1,2].map(m=>cal.map(p=>Math.max(p[0].peak[m],p[1].peak[m])).sort((a,b)=>a-b)[rank-1]);
 if(Math.abs(factors[0]-2.3376069)>1e-6)throw Error("147 calibration regression "+factors[0]);
 function stats(pairs,m){
  const f=factors[m],ei=m===0?0:1;let both=0,runs=0,total=0,avail=0,post=0,postAvail=0,viol=0,resetSum=0,resets=0,bad=0;
  for(const p of pairs){if(p.every(a=>a.peak[m]<=f))both++;
   for(const a of p){if(a.peak[m]<=f)runs++;if(a.accepted[ei]){resets++;resetSum+=a.reset[ei]**2;if(a.reset[ei]>5)bad++}
    for(let j=0;j<steps;j++){const bound=f*a.B[m][j];total++;if(j>=8999)post++;if(bound<=8){avail++;if(j>=8999)postAvail++;if(a.E[ei][j]>bound)viol++}}
   }
  }
  return {both,pairs:pairs.length,runs,available:avail/total,postAvailable:postAvail/post,violations:viol,availableCount:avail,resetRMSE:resets?Math.sqrt(resetSum/resets):null,resets,bad};
 }
 const report={rank,factors,groups:{}};
 for(const [label,start,n,stress] of [["nominal",2001,64,"nominal"],["bias2",3001,32,"bias2"],["correlated",4001,16,"correlated"],["falseStatic",5001,16,"falseStatic"]]){
  const pairs=group(start,n,stress);
  report.groups[label]=[0,1,2].map(m=>stats(pairs,m));
 }
 if(report.groups.nominal[0].both!==62||report.groups.nominal[1].resetRMSE>=report.groups.nominal[0].resetRMSE||report.groups.falseStatic[2].bad===0)throw Error("expected comparison");
 report.trials=trialCount;report.steps=trialCount*steps;report.checks=checks+2;return report;
}
console.log(JSON.stringify(run149(),null,2));
