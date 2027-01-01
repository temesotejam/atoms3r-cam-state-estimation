// #270 coverage and asynchronous gravity rescue; node tests/gyro_gravity_coverage.js
function experiment(){
 const N=128,rad=Math.PI/180,dt=.005,Q=1e-6*dt,R=.004**2,P0=.03**2,TTL=300,gate=3.841458821;
 let checks=0,steps=0,updates=0; const ck=(b,m)=>{checks++;if(!b)throw Error(m)};
 const arms=["hard","count","gap100","contiguous"];
 function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296}}
 function run(w,sd,scenario,delay,mode,arm,i){
  const u=rng(0xe3c07d19^Math.imul(i+1,0x85ebca6b)),v=rng(0x7ba313d5^Math.imul(i+1,0x9e3779b9));
  const g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
  const truth=sd*g(),falseLow=v()<.05,burst=v()<.05;
  const dirty=t=>scenario==="pulse"?(t>=800&&t<1400||t>=2600&&t<3200):scenario==="persistent"?t>=800:false;
  const packets=[];
  for(let end=200;end<4000;end+=200)for(const kind of ["v","s"]){
    const epoch=Math.floor(end/2000),start=end-(kind==="v"?300:w);
    const drop=v()<.1,jitter=50*Math.floor(v()*7),dup=v()<.15,extra=50*(1+Math.floor(v()*6));
    if(start<epoch*2000||drop||(mode==="absent"&&kind==="s"))continue;
    let d=false;for(let t=start;t<=end;t+=50)d||=dirty(t);
    const state=kind==="v"?(d&&!falseLow?"M":"L"):(d&&!(mode==="burst"&&burst)?"M":"S");
    const q={kind,state,start,end,epoch,seq:end/200,arr:end+delay+jitter};packets.push(q);
    if(dup)packets.push({...q,arr:q.arr+extra});
  }
  packets.sort((a,b)=>a.arr-b.arr||a.seq-b.seq);
  let st={v:null,s:null},epoch=0,idx=0,count=0,begin=0,lastEnd=0,maxGap=0,x=0,p=P0,reject=0,dirtyN=0,dirtyAccept=0,dirtyRescue=0,rescues=0,peak=0,eligible=0,cleanEligible=0;
  const reset=()=>{count=0;begin=lastEnd=maxGap=0};
  for(let k=1;k<=800;k++){
   const gyro=.001/Math.sqrt(dt)*g();x+=gyro*dt;p+=Q;steps++;
   if(k%10)continue;
   const t=k*5,active=dirty(t);
   if(t===2000){epoch=1;st={v:null,s:null};reset()}
   while(idx<packets.length&&packets[idx].arr<=t){
    const q=packets[idx++],prev=st[q.kind];
    if(q.epoch!==epoch||q.start>q.end||q.end>t||q.start<epoch*2000||q.end>=(epoch+1)*2000||(prev&&(q.seq<=prev.seq||q.end<=prev.end)))continue;
    if(q.kind==="s"){
     if(q.state!=="S")reset();
     else{
      const gap=Math.max(0,q.start-lastEnd),limit=arm==="contiguous"?0:100;
      const chain=count>0&&prev&&prev.state==="S"&&q.seq===prev.seq+1&&q.end-prev.end===200&&(arm==="count"||arm==="hard"||gap<=limit);
      if(chain){count=Math.min(255,count+1);maxGap=Math.max(maxGap,gap);lastEnd=q.end}
      else{count=1;begin=q.start;lastEnd=q.end;maxGap=0}
     }
    }
    st[q.kind]=q;
   }
   const fresh=(q,pos)=>q&&t-(pos?q.start:q.end)<=TTL;
   let state="U";
   if((fresh(st.v,false)&&st.v.state==="M")||(fresh(st.s,false)&&st.s.state==="M"))state="M";
   else if(fresh(st.s,true)&&st.s.state==="S")state="S";
   if(state==="M")reset();
   const qualified=state==="S"&&count>=3&&((arm==="count"||arm==="hard")||lastEnd-begin>=500);
   if(qualified){ck(st.s.epoch===epoch&&t-st.s.start<=TTL,"fresh");if(arm==="contiguous")ck(maxGap===0&&lastEnd-begin>=500,"coverage");if(arm==="gap100")ck(maxGap<=100,"gap bound")}
   if(k%20)continue;
   updates++;
   const z=truth+(active?5*rad:0)+.004*g(),norm=1+.002*g(),e=z-x;
   const veto=arm!=="hard"&&state==="M";
   let accept=false,rescue=false,prior=p,r=R;
   if(!veto&&Math.abs(norm-1)<=.03){
    if(e*e/(p+R)<=gate){accept=true;reject=0}
    else{reject=Math.min(255,reject+1);
     if(arm!=="hard"&&qualified&&reject>=3&&Math.abs(gyro)<=.05){prior=Math.max(p,(3*rad)**2);r=Math.max(R,prior*(Math.abs(e)/rad-1));accept=true;rescue=true}
    }
   }else reject=0;
   if(qualified){eligible++;if(!active)cleanEligible++}
   if(accept){const K=prior/(prior+r),dx=K*e;x+=dx;p=(1-K)**2*prior+K*K*r;if(rescue){rescues++;ck(Math.abs(dx)<=rad+1e-12&&qualified,"cap")}}
   if(veto)ck(!accept,"veto");if(mode==="absent")ck(!rescue&&!qualified,"absent");
   const err=Math.abs(x-truth)/rad;
   if(active){dirtyN++;dirtyAccept+=+accept;dirtyRescue+=+rescue;peak=Math.max(peak,err)}
   ck(Number.isFinite(x)&&Number.isFinite(p)&&p>0,"finite");
  }
  return {final:Math.abs(x-truth)/rad,peak,dirtyN,dirtyAccept,dirtyRescue,rescues,eligible,cleanEligible};
 }
 const pct=(a,p)=>a.sort((x,y)=>x-y)[Math.ceil(a.length*p)-1],rows=[];
 for(const w of [100,200,300])for(const sd of [.03,.06])for(const scenario of ["clean","pulse","persistent"])for(const delay of [0,100])for(const mode of ["ideal","burst","absent"])for(const arm of arms){
  const a=Array.from({length:N},(_,i)=>run(w,sd,scenario,delay,mode,arm,i));
  const row={w,sd,scenario,delay,mode,arm,rmse:Math.sqrt(a.reduce((s,x)=>s+x.final**2,0)/N),peak95:pct(a.map(x=>x.peak),.95),p99:pct(a.map(x=>x.final),.99)};
  for(const key of ["dirtyN","dirtyAccept","dirtyRescue","rescues","eligible","cleanEligible"])row[key]=a.reduce((s,x)=>s+x[key],0);
  rows.push(row);
 }
 ck(rows.length===432&&steps===rows.length*N*800&&updates===rows.length*N*40,"counts");
 ck(rows.filter(r=>r.mode==="absent"||r.arm==="hard").every(r=>r.rescues===0),"no rescue");
 ck(rows.filter(r=>r.w===100&&r.arm==="contiguous").every(r=>r.eligible===0),"disjoint windows");
 ck(rows.filter(r=>r.w===300&&r.delay===100).every(r=>r.eligible===0),"window exceeds TTL");
 return {N,steps,updates,checks,rows};
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
