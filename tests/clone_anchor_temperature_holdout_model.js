// Research 153: frozen 152 budgets, new seeds and temperature ramp; synthetic JS double.
// Trial model from 152, pinned 14342e03c58f01b1cef6ab548ee4fc7b7d141033.
// node tests/clone_anchor_temperature_holdout_model.js
function run153(){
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
  let b=sample(imu,.012*(stress==="bias2"?2:1)),ba=[0,0,0],truth=id(),qa=id(),qw=id(),da=id(),ref=null,pending=null,lastVision=0,bs=1,bw=1,bc=1,bd=1;
  let sum=[0,0,0],ss=0,count=0,noise=[0,0,0],block=[0,0,0],bss=0,reset=[null,null],accepted=[false,false];
  const E=[new Float64Array(steps),new Float64Array(steps)],B=Array.from({length:4},()=>new Float64Array(steps)),peak=[0,0,0,0],H=new Float64Array(steps);
  const rise=stress==='warm40'?40:stress.startsWith('warm20')?20:0;
  const thermalAxis=[1,-.5,.75].map((v,j)=>v*((seed>>j)&1?1:-1));
  let thermalArea=0;
  for(let k=1;k<=steps;k++){
   const t=k*dt,stop=(t>=24&&t<=26)||(t>=44&&t<=46),rate=stop?[0,0,0]:[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
   const deltaT=rise*t/60; // imposed temperature relative to start, K, exact synthetic input
   thermalArea+=Math.sqrt(3)*.02*deltaT*dt; // conservative extra allowance in degrees, not estimator correction
   const g=[];for(let j=0;j<3;j++){b[j]+=.00031622776601683794*Math.sqrt(dt)*imu();g[j]=rate[j]+b[j]+.015*imu()+thermalAxis[j]*.02*deltaT/D}
   truth=unit(mul(truth,exp(sc(rate,dt))));
   const h=(outage?.25*Math.max(0,Math.min(1,(t-10)/10,(40-t)/10)):0)+(stress==="falseStatic"&&k>=8901&&k<=9000?.25:0);
   const x=sample(an,.015); const rho=stress==="correlated"?.95:(stress==="rho99"||stress==="warm20rho99")?.99:0; noise=k>1?add(sc(noise,rho),sc(x,Math.sqrt(1-rho*rho))):x;
   const acc=add(rot(inv(truth),[h,0,1]),noise);
   const dq=exp(sc(sub(g,ba),dt));qa=unit(mul(qa,dq));qw=k<=9000?qa:unit(mul(qw,dq));da=unit(mul(da,dq));
   const inc=dt*(t-lastVision<=.25?.33:.58);bs+=inc;bw+=inc;bc+=inc;bd+=inc;
   if(k>=8901&&k<=9000){const z=rot(qw,acc);sum=add(sum,z);block=add(block,z);ss+=dot(acc,acc);count++;if(count%20===0){const bm=sc(block,1/20);bss+=dot(bm,bm);block=[0,0,0]}}
   if(k===9000){
    const n=norm(acc);
    if(n>=.9&&n<=1.1){const q=align(qa,sc(acc,1/n));if(q){qa=q;bs=1;accepted[0]=true;reset[0]=tilt(truth,qa)}}
    const mean=sc(sum,1/count),mag=norm(mean),sd=Math.sqrt(Math.max(0,ss/count-mag*mag));
    if(count===100&&mag>=.9&&mag<=1.1&&sd<=.04){const q=align(qw,rot(inv(qw),sc(mean,1/mag)));if(q){qw=q;bw=1;bc=.25;thermalArea=0;const se=Math.sqrt(Math.max(0,(bss-5*dot(mean,mean))/20))/mag*D;bd=Math.max(.25,se/2.2825241);accepted[1]=true;reset[1]=tilt(truth,qw)}}
   }
   const e0=tilt(truth,qa),e1=tilt(truth,qw);E[0][k-1]=e0;E[1][k-1]=e1;
   H[k-1]=thermalArea; B[0][k-1]=bs;B[1][k-1]=bw;B[2][k-1]=bc;B[3][k-1]=bd;
   peak[0]=Math.max(peak[0],e0/bs);peak[1]=Math.max(peak[1],e1/bw);peak[2]=Math.max(peak[2],e1/bc);peak[3]=Math.max(peak[3],e1/bd);
   if(k%20===0){
    if(pending!==null)throw Error("pending");
    const obs=mul(truth,exp(sample(vis,sv/Math.sqrt(2))));
    if(ref)pending={due:k+2,ra:log(mul(inv(mul(inv(ref),obs)),da)),drop:outage&&t>=10&&t<=40};
    ref=obs;da=id();
   }
   if(pending&&pending.due===k){const gain=(1-Math.exp(-.1/8))/.1;
    if(!pending.drop&&norm(pending.ra)<=5/D){ba=clamp(add(ba,sc(pending.ra,gain)),.2);lastVision=t}pending=null;
   }
   if(k%200===0){if(!Number.isFinite(e0+e1)||Math.abs(norm(qw)-1)>1e-10||Math.abs(norm(qa)-1)>1e-10||norm(ba)>.20000001||bd<bc-1e-9||bc>bw+1e-9||k<9000&&Math.abs(e0-e1)>1e-9)throw Error("state");checks++}
  }
  return {E,B,peak,reset,accepted,H};
 }
 // Age term is the window-wide raw budget minus its constant 1-degree intercept.
 const age=(a,j)=>Math.max(0,a.B[1][j]-1);
 const initial=(a,m,j)=>Math.max(.25,a.B[m][j]-age(a,j));
 // No refitting on the new data. Rounded-up coefficients from research 152 table.
 const ct=3.881;
 const group=(start,n,stress)=>Array.from({length:n},(_,i)=>[trial(start+i,false,stress),trial(start+i,true,stress)]);
 const methods=[
  {name:"joint-wide",m:1,c:2.787,split:false},
  {name:"joint-adaptive",m:3,c:5.231,split:false},
  {name:"split-fixed",m:2,c:5.280,split:true},
  {name:"split-adaptive",m:3,c:5.231,split:true},
  {name:"split-fixed-thermal",m:2,c:5.280,split:true,thermal:true}
 ];
 const bound=(a,x,j)=>(x.split?x.c*initial(a,x.m,j)+ct*age(a,j):x.c*a.B[x.m][j])+(x.thermal?a.H[j]:0);
 function stats(pairs,x){
  let both=0,avail=0,total=0,post=0,postAvail=0,viol=0,unsafe=0,resetBad=0,resetCount=0;
  for(const pair of pairs){
   let ok=true;
   for(const a of pair){
    if(a.accepted[1]){resetCount++;if(a.reset[1]>5)resetBad++}
    for(let j=0;j<steps;j++){
     const b=bound(a,x,j),e=a.E[1][j];
     if(!(b>=0&&Number.isFinite(b)))throw Error("invalid bound");
     if(x.split&&j===8999&&a.accepted[1]&&Math.abs(b-x.c*initial(a,x.m,j))>1e-8)throw Error("reset age");
     if(e>b+1e-12)ok=false;
     total++;if(j>=8999)post++;
     if(b<=8){avail++;if(j>=8999)postAvail++;if(e>b+1e-12)viol++;if(e>8)unsafe++}
    }
   }
   if(ok)both++;
  }
  return {both,pairs:pairs.length,available:100*avail/total,postAvailable:100*postAvail/post,viol,unsafe,avail,resetBad,resetCount};
 }
 const report={ct,methods,groups:{}};
 // Disjoint seed ranges from all 152 training, calibration and evaluation groups.
 for(const [label,start,n,stress] of [["nominal",31001,48,"nominal"],["bias2",32001,24,"bias2"],["correlated",33001,24,"correlated"],["rho99",34001,24,"rho99"],["warm20",35001,24,"warm20"],["warm40",36001,24,"warm40"],["warm20rho99",37001,24,"warm20rho99"],["falseStatic",38001,16,"falseStatic"]]){
  const pairs=group(start,n,stress);
  const rows=methods.map(x=>stats(pairs,x));
  if(rows[4].both<rows[2].both||rows[4].avail>rows[2].avail)throw Error("thermal monotonicity");
  if(!stress.startsWith("warm")&&JSON.stringify(rows[4])!==JSON.stringify(rows[2]))throw Error("zero thermal identity");
  for(const p of pairs)for(const a of p){
   if(a.accepted[1]&&a.H[8999]!==0)throw Error("thermal reset");
   if(!Number.isFinite(a.H[steps-1])||a.H[steps-1]<0)throw Error("thermal finite");
  }
  report.groups[label]=rows;
 }
 report.trials=trialCount;report.steps=trialCount*steps;report.periodicChecks=checks;return report;
}
console.log(JSON.stringify(run153(),null,2));
