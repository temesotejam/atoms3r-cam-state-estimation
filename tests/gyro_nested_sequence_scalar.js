// #249: linear scalar continuous delayed clone, rejection and reference policy.
// Run: node tests/gyro_nested_sequence_scalar.js
function run(){
 const f=Math.fround,id=x=>x,I=n=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(v=>v[j])),mm=(a,b,F)=>a.map(v=>b[0].map((_,j)=>v.reduce((s,x,k)=>F(s+F(x*b[k][j])),0))),cov=(p,t,F)=>{let a=mm(mm(t,p,F),tr(t),F);return a.map((v,i)=>v.map((x,j)=>F(F(x*.5)+F(a[j][i]*.5))))},diag=a=>a.map((x,i)=>a.map((_,j)=>i===j?x:0)),check=(x,msg)=>{if(!x)throw Error(msg)};
 const s={sequences:0,frames:0,steps:0,accept:0,nisReject:0,limitReject:0,invalidReject:0,zeroLag:0,zeroLagLost:0,maxRelativeVarianceError:0,maxNisRelativeError:0,gaugeMaxError:0,wrongRelativeCap:0};
 function prop(p,dt,q,F){let a=I(p.length);a[0][1]=F(-dt);let o=cov(p,a,F);o[0][0]=F(o[0][0]+F(q*dt));return o}
 function clone(p,n,F){return cov(p,n?[[0,0,0],[0,1,0],[0,0,1],[1,0,0]]:[[1,0,0],[0,1,0],[0,0,1],[1,0,0]],F)}
 function attempt(p,obs,R,n,F,cap=.2,gate=9){
  if(!Number.isFinite(obs)||!(R>0))return {status:"invalidReject"};
  const h=n?[0,0,0,1]:[0,0,-1,1],u=mm(p,h.map(x=>[x]),F).map(a=>a[0]),S=F(mm([h],u.map(x=>[x]),F)[0][0]+R),nis=F(F(obs*obs)/S);
  if(!(S>0)||!Number.isFinite(nis))return {status:"invalidReject"};
  if(nis>gate)return {status:"nisReject",nis};
  const k=u.map(x=>F(x/S)),dx=k.map(x=>F(x*obs)),angles=n?[dx[2],F(dx[2]+dx[3]),F(F(dx[2]+dx[3])+dx[0])]:[dx[2],dx[3],dx[0]];
  if(angles.some(x=>Math.abs(x)>cap))return {status:"limitReject",nis,wrong:n&&[dx[0],dx[2],dx[3]].every(x=>Math.abs(x)<=cap)};
  const a=I(4).map((v,i)=>v.map((x,j)=>F(x-F(k[i]*h[j])))),p2=cov(p,a,F);
  for(let i=0;i<4;i++)for(let j=0;j<4;j++)p2[i][j]=F(p2[i][j]+F(F(k[i]*k[j])*R));
  return {status:"accept",nis,p:p2}
 }
 function promote(p,n,accept,F){return cov(p,n?(accept?[[1,0,0,0],[0,1,0,0],[0,0,1,1]]:[[1,0,0,1],[0,1,0,0],[0,0,1,0]]):(accept?[[1,0,0,0],[0,1,0,0],[0,0,0,1]]:[[1,0,0,0],[0,1,0,0],[0,0,1,0]]),F)}
 function rel(p){return cov(p,[[1,0,-1],[0,1,0],[0,0,1]],id)}
 for(const hz of [200,1000])for(const lag of [0,1,4,10])for(const scale of [1e-5,1e-3,1])for(const corr of [0,.5])for(const cap of [.015,.2]){
  const dt=1/hz,q=scale*.002,R=scale*.0004,b=scale*.003;
  let N=diag([scale*.001,b,.09]);N[0][1]=N[1][0]=corr*Math.sqrt(N[0][0]*b);
  let A=cov(N,[[1,0,1],[0,1,0],[0,0,1]],id),G=N.map(v=>v.map(f));G[2][2]=f(.9);N=N.map(v=>v.map(f));s.sequences++;
  for(let frame=0;frame<80;frame++){
   for(let i=0;i<Math.round(hz/10)-lag;i++){N=prop(N,dt,q,f);A=prop(A,dt,q,id);G=prop(G,dt,q,f);s.steps++}
   N=clone(N,true,f);A=clone(A,false,id);G=clone(G,true,f);
   for(let i=0;i<lag;i++){N=prop(N,dt,q,f);A=prop(A,dt,q,id);G=prop(G,dt,q,f);s.steps++}
   const factor=frame%11===0?4:frame%7===0?2.6:Math.sin(frame*1.71)*.6,obs=frame%13===0?NaN:factor*Math.sqrt(N[3][3]+R);
   const old=JSON.stringify(N),u=attempt(N,obs,R,true,f,cap),v=attempt(A,obs,R,false,id,cap),g=attempt(G,obs,R,true,f,cap);
   check(JSON.stringify(N)===old,"mutation");check(u.status===v.status&&u.status===g.status,"status "+[hz,lag,scale,corr,cap,frame,u.status,v.status,g.status]);
   if(u.nis!==undefined)s.maxNisRelativeError=Math.max(s.maxNisRelativeError,Math.abs(u.nis-v.nis)/Math.max(1e-30,Math.abs(v.nis)));
   const ok=u.status==="accept";s[u.status]++;s.frames++;
   N=promote(ok?u.p:N,true,ok,f);A=promote(ok?v.p:A,false,ok,id);G=promote(ok?g.p:G,true,ok,f);
   if(ok&&lag===0){s.zeroLag++;if(N[0][0]!==0)s.zeroLagLost++}
   let a=rel(A);s.maxRelativeVarianceError=Math.max(s.maxRelativeVarianceError,Math.abs(N[0][0]-a[0][0])/Math.max(a[0][0],q*dt));s.gaugeMaxError=Math.max(s.gaugeMaxError,Math.abs(N[0][0]-G[0][0])/Math.max(q*dt,N[0][0]));
   check(N[0][0]>=0&&N[1][1]>=0,"negative")
  }
 }
 const p=diag([.01,.01,.04,.04]);p[2][3]=p[3][2]=.04;
 const bad=attempt(p,.15,.000001,true,f,.2,9);check(bad.status==="limitReject"&&bad.wrong,"absolute correction counterexample");s.wrongRelativeCap++;
 check(s.zeroLagLost===0&&s.maxRelativeVarianceError<.005&&s.maxNisRelativeError<.005&&s.gaugeMaxError<1e-6&&s.nisReject&&s.limitReject&&s.invalidReject,"limits "+JSON.stringify(s));return s
}
console.log(JSON.stringify(run(),null,2));
