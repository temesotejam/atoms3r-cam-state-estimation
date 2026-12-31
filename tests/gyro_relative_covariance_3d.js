// #246 synthetic 3D right-error relative covariance, no hardware dependencies.
// Run: node tests/gyro_relative_covariance_3d.js
function run(){
 const f32=Math.fround, id=x=>x, z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)), I=n=>z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))), tr=a=>a[0].map((_,j)=>a.map(r=>r[j]));
 const mm=(a,b,f=id)=>a.map(r=>b[0].map((_,j)=>r.reduce((s,x,k)=>f(s+f(x*b[k][j])),0)));
 const add=(a,b,f=id)=>a.map((r,i)=>r.map((v,j)=>f(v+b[i][j]))), scale=(a,s)=>a.map(r=>r.map(x=>x*s)), cast=(a,f)=>a.map(r=>r.map(f));
 const norm=a=>Math.hypot(...a.flat()), diff=(a,b)=>norm(add(a,scale(b,-1))), block=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((v,l)=>a[i+k][j+l]=v));
 const sym=(a,f)=>a.map((r,i)=>r.map((v,j)=>f(f(v*.5)+f(a[j][i]*.5))));
 const prop=(p,F,Q,f)=>sym(add(mm(mm(F,p,f),tr(F),f),Q,f),f);
 const cov=[[1,.2,-.1],[.2,.7,.15],[-.1,.15,1.4]], noise=[[1,.25,.1],[.25,2,-.3],[.1,-.3,.7]];
 const rot=v=>{const t=Math.hypot(...v),[x,y,w]=v, K=[[0,-w,y],[w,0,-x],[-y,x,0]], K2=mm(K,K);const a=t<1e-6?1-t*t/6:Math.sin(t)/t,b=t<1e-6?.5-t*t/24:(1-Math.cos(t))/(t*t),c=t<1e-4?1/6-t*t/120:(t-Math.sin(t))/(t*t*t);return {A:add(add(I(3),scale(K,-a)),scale(K2,b)),J:add(add(I(3),scale(K,-b)),scale(K2,c))}};
 const chol=(s,f)=>{let l=z(3,3);for(let i=0;i<3;i++)for(let j=0;j<=i;j++){let x=s[i][j];for(let k=0;k<j;k++)x=f(x-f(l[i][k]*l[j][k]));if(i===j){if(!(x>0))return null;l[i][j]=f(Math.sqrt(x));}else l[i][j]=f(x/l[j][j]);}return l;};
 const nis=(l,y,f)=>{if(!l)return Infinity;let v=[];for(let i=0;i<3;i++){let x=y[i];for(let j=0;j<i;j++)x=f(x-f(l[i][j]*v[j]));v.push(f(x/l[i][i]));}return v.reduce((s,x)=>f(s+f(x*x)),0)};
 const top=a=>a.slice(0,3).map(r=>r.slice(0,3));
 let stats={cases:0,steps:0,observations:0,absNegative:0,absLost:0,relLost:0,absNonPD:0,relNonPD:0,absGate:0,relGate:0,absMaxS:0,relMaxS:0,relMaxV:0,doubleEquivalenceMax:0,gaugeMax:0,naiveGaugeMax:0,zeroNoiseMax:0};
 for(const hz of [200,1000])for(const ms of [10,50,100])for(const C of [1e-4,.01,1])for(const sg of [0,1e-12,1e-8,1e-5])for(const motion of [0,1,2]){
  const dt=1/hz,n=Math.round(ms*hz/1000),b=sg*.1;let pa=z(9,9),pr=z(9,9);
  for(const [i,j] of [[0,0],[0,6],[6,0],[6,6]])block(pa,scale(cov,C),i,j);block(pr,scale(cov,C),6,6);
  block(pa,scale(noise,b),3,3);block(pr,scale(noise,b),3,3);
  let pd=pr, ad=pa;pa=cast(pa,f32);pr=cast(pr,f32);let M=I(3);
  for(let k=0;k<n;k++){
   const u=motion===0?[0,0,0]:[motion*12*Math.sin(.31*k+.2),motion*8*Math.cos(.17*k+.3),motion*5*Math.sin(.11*k+1)];
   const {A,J}=rot(u.map(v=>v*dt)),F=I(9),Q=z(9,9);block(F,A,0,0);block(F,scale(J,-dt),0,3);block(Q,scale(noise,sg*dt),0,0);block(Q,scale(noise,sg*.01*dt),3,3);
   const Ff=cast(F,f32),Qf=cast(Q,f32);
   pa=prop(pa,Ff,Qf,f32);pr=prop(pr,Ff,Qf,f32);pd=prop(pd,F,Q,id);ad=prop(ad,F,Q,id);M=mm(A,M);stats.steps++;
  }
  stats.cases++;
  const H=z(3,9);block(H,I(3),0,0);block(H,scale(M,-1),0,6);
  const G=z(9,3);block(G,M,0,0);block(G,I(3),6,0);
  stats.gaugeMax=Math.max(stats.gaugeMax,norm(mm(H,G)));const Hbad=z(3,9);block(Hbad,I(3),0,0);block(Hbad,scale(I(3),-1),0,6);
  stats.naiveGaugeMax=Math.max(stats.naiveGaugeMax,norm(mm(Hbad,G)));
  const vd=top(pd),va=mm(mm(cast(H,f32),pa,f32),tr(cast(H,f32)),f32),vr=top(pr);
  const vabs64=mm(mm(H,ad),tr(H));stats.doubleEquivalenceMax=Math.max(stats.doubleEquivalenceMax,diff(vabs64,vd));
  if(sg===0)stats.zeroNoiseMax=Math.max(stats.zeroNoiseMax,norm(vr));
  else {stats.relMaxV=Math.max(stats.relMaxV,diff(vr,vd)/norm(vd));if(vr.some((r,i)=>r[i]<=0))stats.relLost++;if(va.some((r,i)=>r[i]<=0))stats.absLost++;}
  if(va.some((r,i)=>r[i]<0))stats.absNegative++;
  for(const R of [1e-12,1e-8,1e-4]){
   const h=1/Math.sqrt(R),Hw=scale(H,h),Hf=cast(Hw,f32);
   const Sd=add(I(3),scale(vd,1/R)),Sa=sym(add(I(3),mm(Hf,mm(pa,tr(Hf),f32),f32),f32),f32);
   const Sr=sym(add(I(3),cast(scale(vr,f32(f32(h)*f32(h))),f32),f32),f32);
   stats.absMaxS=Math.max(stats.absMaxS,diff(Sa,Sd)/norm(Sd));stats.relMaxS=Math.max(stats.relMaxS,diff(Sr,Sd)/norm(Sd));
   const ld=chol(Sd,id),la=chol(Sa,f32),lr=chol(Sr,f32);
   if(!la)stats.absNonPD++;if(!lr)stats.relNonPD++;
   for(const target of [3,10]){
    const v=[Math.sqrt(target/3),-Math.sqrt(target/3),Math.sqrt(target/3)],y=mm(ld,v.map(x=>[x])).map(r=>r[0]),yf=y.map(f32);
    const truth=nis(ld,y,id)<=7.815; if((nis(la,yf,f32)<=7.815)!==truth)stats.absGate++;if((nis(lr,yf,f32)<=7.815)!==truth)stats.relGate++;
    stats.observations++;
   }
  }
 }
 if(stats.relLost||stats.relNonPD||stats.relGate||stats.relMaxV>1e-4||stats.relMaxS>1e-4||stats.zeroNoiseMax!==0||stats.gaugeMax>1e-12||stats.naiveGaugeMax<.01||stats.doubleEquivalenceMax>1e-12||stats.absGate===0)throw Error(JSON.stringify(stats));
 return stats;
}
console.log(JSON.stringify(run(), null, 2));
