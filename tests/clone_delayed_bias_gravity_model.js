// Research 141: same synthetic streams as 140, double precision, not firmware.
// Run: node tests/clone_delayed_bias_gravity_model.js
function run141(){
 const dt=.005, steps=12000, seeds=8, deg=180/Math.PI, sv=.25/deg;
 const add=(a,b)=>a.map((v,i)=>v+b[i]), sub=(a,b)=>a.map((v,i)=>v-b[i]), sc=(a,k)=>a.map(v=>v*k), norm=a=>Math.hypot(...a), cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const id=()=>[1,0,0,0], inv=q=>[q[0],-q[1],-q[2],-q[3]], mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const unit=q=>sc(q,1/norm(q)), exp=v=>{const n=norm(v);return n<1e-12?unit([1,...sc(v,.5)]):[Math.cos(n/2),...sc(v,Math.sin(n/2)/n)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=sc(q,-1);const v=q.slice(1),n=norm(v);return n<1e-12?sc(v,2):sc(v,2*Math.atan2(n,q[0])/n)};
 const rot=(q,v)=>mul(mul(q,[0,...v]),inv(q)).slice(1), clamp=(v,m)=>norm(v)>m?sc(v,m/norm(v)):v;
 function rng(seed){let s=seed>>>0;return ()=>{let z=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;z+=((s>>>0)+.5)/4294967296}return z}}
 const modes=[["pi",0,false],["ind10",10,false],["ind20",20,false],["shared10",10,true],["shared20",20,true]], result={};let checks=0;
 function check(x){if(!x)throw Error("check "+checks);checks++}
 for(const stress of [false,true])for(const [name,hz,shared] of modes){
  const all={sq:0,final:0,stress:0,after:0,bias:0,accept:0,reject:0,pending:0,gravity:0};
  for(let seed=1;seed<=seeds;seed++){
   const imu=rng(seed),vision=rng(seed^0x9e3779b9),accNoise=rng(seed^0x85ebca6b),sample=(r,s)=>[s*r(),s*r(),s*r()];
   let b=sample(imu,.012), bh=[0,0,0], truth=id(),q=id(),delta=id(),ref=null, pending=null, frames=0,accepted=0,rejected=0;
   const period=hz?200/hz:steps+1,T=period*dt,gain=hz?(1-Math.exp(-T/8))/T:0;
   for(let k=1;k<=steps;k++){
    const t=k*dt,rate=[.43*Math.sin(.8*t)+.15,.34*Math.cos(1.1*t)-.09,.31+.21*Math.sin(.53*t)];
    const g=[];for(let j=0;j<3;j++){b[j]+=.00031622776601683794*Math.sqrt(dt)*imu();g[j]=rate[j]+b[j]+.015*imu()}
    truth=mul(truth,exp(sc(rate,dt)));
    const h=stress&&k>4000&&k<=6000?.25:0,acc=add(rot(inv(truth),[h,0,1]),sample(accNoise,.015)), corrected=sub(g,bh);
    q=unit(mul(q,exp(sc(corrected,dt))));
    if(hz)delta=unit(mul(delta,exp(sc(corrected,dt))));
    const n=norm(acc);
    if(n>=.9&&n<=1.1){
      const e=cross(sc(acc,1/n),rot(inv(q),[0,0,1]));
      q=unit(mul(q,exp(sc(e,1.5*dt))));bh=clamp(sub(bh,sc(e,.08*dt)),.2);all.gravity++;
    }
    if(hz&&k%period===0){
      check(pending===null);frames++;
      const obs=shared?mul(truth,exp(sample(vision,sv/Math.sqrt(2)))):truth;
      if(ref!==null){
        const noisy=shared?obs:mul(truth,exp(sample(vision,sv)));
        const v=mul(inv(ref),noisy), r=log(mul(inv(v),delta));
        pending={due:k+2,r};
      }
      ref=obs;delta=id();
    }
    if(pending&&pending.due===k){
      if(norm(pending.r)>5/deg)rejected++;
      else {bh=clamp(add(bh,sc(pending.r,gain)),.2);accepted++}
      pending=null;
    }
    const e=norm(log(mul(inv(truth),q)))*deg;
    all.sq+=e*e;if(k>4000&&k<=6000)all.stress+=e*e;if(k>6000)all.after+=e*e;
    if(k===steps){all.final+=e*e;all.bias+=(norm(sub(bh,b))*deg)**2}
    if(k%200===0)check(Number.isFinite(e)&&Math.abs(norm(q)-1)<1e-10&&norm(bh)<=.20000001);
   }
   check(frames===(hz?60*hz:0));check(accepted+rejected+(pending?1:0)===Math.max(0,frames-1));all.accept+=accepted;all.reject+=rejected;all.pending+=pending?1:0;
  }
  result[(stress?"stress_":"clean_")+name]={rmse:Math.sqrt(all.sq/(steps*seeds)),final:Math.sqrt(all.final/seeds),window:Math.sqrt(all.stress/(2000*seeds)),after:Math.sqrt(all.after/(6000*seeds)),bias:Math.sqrt(all.bias/seeds),accept:all.accept,reject:all.reject,pending:all.pending,gravity:all.gravity};
 }
 check(Math.abs(result.clean_pi.rmse-3.3584)<.02);check(Math.abs(result.stress_pi.rmse-6.8917133)<.02);
 return {checks,steps:steps*seeds*modes.length*2,result};
}
console.log(JSON.stringify(run141(),null,2));
