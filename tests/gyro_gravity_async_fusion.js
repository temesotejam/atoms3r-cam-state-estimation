// #269 scalar fusion + asynchronous evidence transport; node tests/gyro_gravity_async_fusion.js
function experiment(){
  const N=128,rad=Math.PI/180,dt=.005,Q=1e-6*dt,R=.004**2,P0=.03**2,TTL=300,gate=3.841458821;
  let checks=0,steps=0,updates=0;
  const check=(b,m)=>{checks++;if(!b)throw Error(m)};
  const arms=["hard","arrival","end","whole","whole-history","whole-soft"];
  function rng(seed){let s=seed>>>0;return()=>{s=(Math.imul(s,1664525)+1013904223)>>>0;return(s+.5)/4294967296}}
  function run(sd,scenario,delay,mode,arm,i){
    const u=rng(0xf4a291d3^Math.imul(i+1,0x85ebca6b)),v=rng(0xb761d4a9^Math.imul(i+1,0x9e3779b9));
    const g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
    const truth=sd*g(),falseLow=v()<.05,burst=v()<.05;
    const dirty=t=>scenario==="pulse"?(t>=800&&t<1400||t>=2600&&t<3200):scenario==="persistent"?t>=800:false;
    const packets=[];
    for(let end=200;end<4000;end+=200){
      const epoch=Math.floor(end/2000);
      for(const kind of ["v","s"]){
        const start=end-(kind==="v"?300:100);
        if(start<epoch*2000)continue;
        let d=false;for(let t=start;t<=end;t+=50)d||=dirty(t);
        const drop=v()<.1,jitter=50*Math.floor(v()*7),dup=v()<.15,extra=50*(1+Math.floor(v()*6));
        if(drop||(mode==="absent"&&kind==="s"))continue;
        const state=kind==="v"?(d&&!falseLow?"M":"L"):(d&&!(mode==="burst"&&burst)?"M":"S");
        const p={kind,state,start,end,epoch,seq:end/200,arr:end+delay+jitter};packets.push(p);
        if(dup)packets.push({...p,arr:p.arr+extra});
      }
    }
    packets.sort((a,b)=>a.arr-b.arr||a.seq-b.seq);
    let st={v:null,s:null},epoch=0,idx=0,confirm=0,x=0,p=P0,reject=0,dirtyN=0,cleanN=0,dirtyAccept=0,cleanAccept=0,dirtyRescue=0,rescues=0,peak=0,eligible=0,normalS=0,dirtyS=0,wrong=0;
    for(let k=1;k<=800;k++){
      const gyro=.001/Math.sqrt(dt)*g();x+=gyro*dt;p+=Q;steps++;
      if(k%10)continue;
      const t=k*5,active=dirty(t);
      if(t===2000){epoch=1;st={v:null,s:null};confirm=0;}
      while(idx<packets.length&&packets[idx].arr<=t){
        const q=packets[idx++],prev=st[q.kind];
        if(arm!=="arrival"&&(q.epoch!==epoch||q.start>q.end||q.end>t||q.start<epoch*2000||q.end>=(epoch+1)*2000||(prev&&(q.seq<=prev.seq||q.end<=prev.end))))continue;
        if(q.kind==="s"){
          if(q.state==="S"){
            if(!prev||q.seq!==prev.seq||q.epoch!==prev.epoch)confirm=prev&&prev.state==="S"&&prev.epoch===q.epoch&&q.seq===prev.seq+1&&q.end-prev.end===200?Math.min(3,confirm+1):1;
          }else confirm=0;
        }
        st[q.kind]={...q};
      }
      const fresh=(q,pos)=>q&&t-(arm==="arrival"?q.arr:(arm.startsWith("whole")&&pos?q.start:q.end))<=TTL;
      let state="U";
      if((fresh(st.v,false)&&st.v.state==="M")||(fresh(st.s,false)&&st.s.state==="M"))state="M";
      else if(fresh(st.s,true)&&st.s.state==="S")state="S";
      if(state==="M"||(state==="U"&&arm!=="whole-history"))confirm=0;
      if(arm!=="arrival"&&state==="S")check(st.s.epoch===epoch&&t-(arm.startsWith("whole")?st.s.start:st.s.end)<=TTL,"strict S");
      if(mode==="absent")check(state!=="S"&&confirm===0,"low flow is not positive");
      if(k%20)continue;
      updates++;
      const z=truth+(active?5*rad:0)+.004*g(),norm=1+.002*g(),e=z-x;
      const veto=arm!=="hard"&&state==="M";
      let accept=false,rescue=false,prior=p,r=R;
      if(!veto&&Math.abs(norm-1)<=.03){
        if(e*e/(p+R)<=gate){accept=true;reject=0;if(arm==="whole-soft"&&state==="U")r=16*R;}
        else{
          reject=Math.min(255,reject+1);
          if(arm!=="hard"&&state==="S"&&confirm>=3&&reject>=3&&Math.abs(gyro)<=.05){
            prior=Math.max(p,(3*rad)**2);r=Math.max(R,prior*(Math.abs(e)/rad-1));accept=true;rescue=true;
          }
        }
      }else reject=0;
      if(state==="S"&&confirm>=3)eligible++;
      if(accept){const K=prior/(prior+r),dx=K*e;x+=dx;p=(1-K)**2*prior+K*K*r;
        if(rescue){rescues++;check(Math.abs(dx)<=rad+1e-12&&state==="S"&&confirm>=3&&arm!=="hard","rescue cap");}
      }
      if(veto)check(!accept,"veto");
      if(mode==="absent")check(!rescue,"no independent rescue");
      if(arm==="arrival"&&state==="S"&&st.s.epoch!==epoch)wrong++;
      const err=Math.abs(x-truth)/rad;
      if(active){dirtyN++;dirtyAccept+=+accept;dirtyRescue+=+rescue;dirtyS+=+(state==="S");peak=Math.max(peak,err);}
      else{cleanN++;cleanAccept+=+accept;normalS+=+(state==="S");}
      check(Number.isFinite(x)&&Number.isFinite(p)&&p>0,"finite covariance");
    }
    return {final:Math.abs(x-truth)/rad,peak,dirtyN,cleanN,dirtyAccept,cleanAccept,dirtyRescue,rescues,eligible,normalS,dirtyS,wrong};
  }
  const sum=(a,k)=>a.reduce((s,x)=>s+x[k],0),pct=(a,p)=>a.slice().sort((x,y)=>x-y)[Math.ceil(a.length*p)-1];
  const rows=[];
  for(const sd of [.03,.06])for(const scenario of ["clean","pulse","persistent"])for(const delay of [0,100,300])for(const mode of ["ideal","burst","absent"])for(const arm of arms){
    const a=Array.from({length:N},(_,i)=>run(sd,scenario,delay,mode,arm,i));
    const row={sd,scenario,delay,mode,arm,rmse:Math.sqrt(a.reduce((s,x)=>s+x.final**2,0)/N),p99:pct(a.map(x=>x.final),.99),peak95:pct(a.map(x=>x.peak),.95)};
    for(const key of ["dirtyN","cleanN","dirtyAccept","cleanAccept","dirtyRescue","rescues","eligible","normalS","dirtyS","wrong"])row[key]=sum(a,key);
    rows.push(row);
  }
  check(rows.length===324&&steps===rows.length*N*800&&updates===rows.length*N*40,"counts");
  check(rows.filter(r=>r.mode==="absent").every(r=>r.rescues===0),"absent all");
  check(rows.filter(r=>r.arm.startsWith("whole")&&r.delay===300).every(r=>r.normalS===0&&r.dirtyS===0&&r.rescues===0),"whole high latency");
  return {N,trajectories:rows.length*N,steps,updates,checks,rows};
}
const a=experiment();if(JSON.stringify(a)!==JSON.stringify(experiment()))throw Error('repro');console.log(JSON.stringify(a,null,2));
