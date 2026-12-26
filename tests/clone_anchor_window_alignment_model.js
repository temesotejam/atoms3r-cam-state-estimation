// Research 148: multi-sample gravity re-alignment, synthetic window only.
// Run: node tests/clone_anchor_window_alignment_model.js
function run148(){
 const D=180/Math.PI,dt=.005,N=100,M=512,sigma=.015,rho=.95;
 const norm=v=>Math.hypot(...v),rot=(v,a)=>[Math.cos(a)*v[0]+Math.sin(a)*v[2],v[1],-Math.sin(a)*v[0]+Math.cos(a)*v[2]];
 const err=v=>Math.atan2(Math.hypot(v[0],v[1]),v[2])*D;
 function rng(seed){let s=seed>>>0;return ()=>{let z=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;z+=((s>>>0)+.5)/4294967296}return z}}
 const cases=["white","correlated","rotation","burst","constant","bias"];
 const modes=["single","raw20","raw100","transport100"];
 const result={};let checks=0;
 for(const c of cases){
  const out=Object.fromEntries(modes.map(m=>[m,{e:[],passed:0,bad:0}]));
  for(let seed=1;seed<=M;seed++){
   const r=rng(seed+10000),a=[],noise=[0,0,0],omega=c==="rotation"?30/D:0;
   for(let i=0;i<N;i++){
    const age=(N-1-i)*dt,theta=-omega*age;
    const h=c==="constant"?.25:c==="burst"&&i>=80?.25:0;
    const u=rot([h,0,1],-theta);
    for(let j=0;j<3;j++){const x=r()*sigma;noise[j]=c==="correlated"?(i===0?x:rho*noise[j]+Math.sqrt(1-rho*rho)*x):x;u[j]+=noise[j]}
    if(c==="bias")u[0]+=.02;
    a.push(u);
   }
   for(const m of modes){
    const n=m==="single"?1:m==="raw20"?20:100;
    const s=[0,0,0];let ss=0;
    for(let i=N-n;i<N;i++){
     const age=(N-1-i)*dt;
     const u=m==="transport100"?rot(a[i],-(omega+.3/D)*age):a[i];
     for(let j=0;j<3;j++)s[j]+=u[j];
     ss+=u.reduce((x,y)=>x+y*y,0);
    }
    const mean=s.map(x=>x/n),mag=norm(mean),var3=Math.max(0,ss/n-mag*mag),e=err(mean);
    const accept=mag>=.9&&mag<=1.1&&Math.sqrt(var3)<=.04;
    if(!Number.isFinite(e)||!Number.isFinite(var3)||e<0||e>180)throw Error("numeric");
    checks++;out[m].e.push(e);if(accept){out[m].passed++;if(e>5)out[m].bad++}
   }
  }
  result[c]=Object.fromEntries(modes.map(m=>{const x=out[m],e=x.e.sort((a,b)=>a-b);return [m,{rmse:Math.sqrt(e.reduce((a,b)=>a+b*b,0)/M),p95:e[Math.ceil(.95*M)-1],accepted:x.passed,badAccepted:x.bad}]}));
 }
 const finiteVarianceFactor=(n)=>{let s=n;for(let k=1;k<n;k++)s+=2*(n-k)*rho**k;return s/n**2};
 if(!(result.white.raw100.rmse<result.white.raw20.rmse&&result.white.raw20.rmse<result.white.single.rmse))throw Error("white");
 if(!(result.correlated.raw100.rmse>3*result.white.raw100.rmse))throw Error("correlation");
 if(!(result.rotation.transport100.rmse<.5&&result.rotation.raw100.rmse>5))throw Error("transport");
 if(!(result.constant.raw100.badAccepted>500&&result.burst.raw100.accepted===0))throw Error("counterexample");
 return {trials:M*cases.length,samples:M*cases.length*N,checks:checks+4,finiteVarianceFactor100:finiteVarianceFactor(100),effectiveN100:1/finiteVarianceFactor(100),result};
}
console.log(JSON.stringify(run148(),null,2));
