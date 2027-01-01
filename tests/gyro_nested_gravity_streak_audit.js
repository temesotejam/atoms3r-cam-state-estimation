// #264: per-trajectory gravity rejection audit. Derived from #263.
// Base e57f9fec159a89cab017aa30bfcc17142962652a, blob 5f281888693430be2f4d7330f97ee0e2bfcb206e. Run: node tests/gyro_nested_gravity_streak_audit.js
function run(visualGate=true,gravityGate=true){
const rotatedQ=true;
const constrained=true; // identical constrained reset in both arms
const id=x=>x,f=Math.fround,Z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>Z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(r=>r[j])),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((v,l)=>a[i+k][j+l]=v)),sc=(a,s)=>a.map(r=>r.map(x=>x*s)),add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sub=(a,b)=>add(a,sc(b,-1)),norm=a=>Math.hypot(...a.flat()),block=(a,i,j,n,m=n)=>a.slice(i,i+n).map(r=>r.slice(j,j+m)),cast=(a,F)=>a.map(r=>r.map(F));
function mm(a,b,F=id){return a.map(r=>b[0].map((_,j)=>{let s=0;for(let k=0;k<r.length;k++)s=F(s+F(r[k]*b[k][j]));return s}))}
function cov(P,T,F=id){let a=mm(mm(T,P,F),tr(T),F);return a.map((r,i)=>r.map((x,j)=>F(F(x*.5)+F(a[j][i]*.5))))}
function coeff(v){let [x,y,z]=v,K=[[0,-z,y],[z,0,-x],[-y,x,0]],E=I(3),J=I(3),p=I(3),fac=1;for(let k=1;k<=12;k++){p=mm(p,K);fac*=k;E=add(E,sc(p,(-1)**k/fac));J=add(J,sc(p,(-1)**k/(fac*(k+1))));}return {A:E,J}}
function solve(S,B,F){let n=S.length,L=Z(n,n),X=B.map(r=>r.slice());for(let i=0;i<n;i++)for(let j=0;j<=i;j++){let s=S[i][j];for(let k=0;k<j;k++)s=F(s-F(L[i][k]*L[j][k]));if(i===j){if(!(s>0))throw Error("innovation not PD");L[i][j]=F(Math.sqrt(s));}else L[i][j]=F(s/L[j][j]);}for(let c=0;c<B[0].length;c++){for(let i=0;i<n;i++){for(let j=0;j<i;j++)X[i][c]=F(X[i][c]-F(L[i][j]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}for(let i=n-1;i>=0;i--){for(let j=i+1;j<n;j++)X[i][c]=F(X[i][c]-F(L[j][i]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}}return X}
function update(P,H,z,F,C,N,abs,wrong=false,gr=null){
if(z.some(x=>!Number.isFinite(x)))return {P,C,N,status:"invalid"};
let U=mm(P,tr(H),F),S=add(cov(P,H,F),I(H.length),F),q=solve(S,z.map(x=>[x]),F),nis=z.reduce((s,x,i)=>F(s+F(x*q[i][0])),0);
if(visualGate&&nis>9)return {P,C,N,status:"nis",nis};
let K=tr(solve(S,tr(U),F)),dx=mm(K,z.map(x=>[x]),F),ac=dx.slice(6,9),d=dx.slice(9,12),l=dx.slice(0,3),ao=abs?d:add(d,mm(C,ac)),ai=abs?l:add(l,mm(N,ao)),peak=Math.max(norm(ai),norm(ao),norm(ac));
if(peak>.15)return {P,C,N,status:"limit",nis,peak};
let T=add(I(12),sc(mm(K,H,F),-1),F),post=add(cov(P,T,F),mm(K,tr(K),F),F),G=I(12),ca=coeff(ac.flat()),co=coeff(ao.flat()),ci=coeff(ai.flat()),Cn=mm(mm(co.A,C),tr(ca.A)),Nn=mm(mm(ci.A,N),tr(co.A));
put(G,ci.J,0,0);put(G,ca.J,6,6);put(G,co.J,9,9);
if(!abs&&!wrong){let D=cross(ao,mm(C,ac),d,C,F),L=cross(ai,mm(N,ao),l,N,F);put(G,D,9,6);put(G,L,0,9);put(G,mm(L,C,F),0,6)}
if(wrong){Cn=C;Nn=N}
if(constrained&&gr)constrainReset(G,gr,ca.A,C,N,co.A,ci.A,abs,F);
let gaugeReset=abs||!gr?null:auditReset(G,gr,ca.A,6);
return {gaugeReset,P:cov(post,G,F),C:Cn,N:Nn,status:"accept",nis,peak,ai:ai.flat(),db:dx.slice(3,6).flat()}}
function cross(a,u,delta,M,F){
const skew=v=>{let [x,y,z]=v.flat();return [[0,-z,y],[z,0,-x],[-y,x,0]]};
let X=skew(a),Y=skew(u),E=skew(delta),D=E,p=I(3),sum=sc(E,.5),fac=2;
for(let k=2;k<=8;k++){p=mm(p,Y,F);D=add(mm(X,D,F),mm(E,p,F),F);fac*=k+1;sum=add(sum,sc(D,1/fac),F)}
return mm(mm(coeff(a.flat()).A,sum,F),M,F)}
// In relative coordinates a global yaw perturbation occupies only the reference block.
// Compare derivative reset transport against the newly evaluated physical gauge.

// Rank-one gauge transport candidate, not the exact reset derivative.
// The dual covector uses only reference attitude; coordinate compatible with absolute model.
function constrainReset(G,gr,Aref,C,N,Ao,Ai,abs,F){
 let n=Z(G.length,1),target=Z(G.length,1),g=gr.map(x=>[x]);
 put(n,g,6,0);put(target,mm(Aref,g),6,0);
 if(abs){let go=C?mm(C,g):null,gi=C?mm(N,go):mm(N,g);
 put(n,gi,0,0);put(target,mm(Ai,gi),0,0);
 if(C){put(n,go,9,0);put(target,mm(Ao,go),9,0)}}
 let residual=sub(target,mm(G,n)),den=norm(g)**2;
 for(let i=0;i<G.length;i++)for(let j=0;j<3;j++)G[i][6+j]=F(G[i][6+j]+F(residual[i][0]*gr[j]/den));
}

function auditReset(G,gr,A,idx){
 let n=Z(G.length,1), target=Z(G.length,1);
 put(n,gr.map(x=>[x]),idx,0); put(target,mm(A,gr.map(x=>[x])),idx,0);
 let transported=mm(G,n), delta=sub(transported,target);
 return {local:norm(block(delta,0,0,idx,1)),total:norm(delta),other:idx+3<G.length?norm(block(delta,idx+3,0,G.length-idx-3,1)):0};
}
function gravity(v,measured,sigma){
 let {P,F,M,R,abs}=v, g=R.map(row=>row[2]), gr=mm(tr(M),g.map(x=>[x])).flat();
 let skew=([x,y,z])=>[[0,-z,y],[z,0,-x],[-y,x,0]], cr=(a,b)=>mm(skew(a),b.map(x=>[x])).flat(), unit=a=>a.map(x=>x/Math.hypot(...a));
 let t=unit(cr(g,Math.abs(g[0])<.8?[1,0,0]:[0,1,0])), B=[t,cr(g,t)], D=sc(mm(B,skew(g)),1/sigma), H=Z(2,9);
 put(H,D,0,0);if(!abs)put(H,mm(D,M),0,6);
 let n=(abs?[...g,0,0,0,...gr]:[0,0,0,0,0,0,...gr]).map(x=>[x]), gauge=norm(mm(H,n));
 H=cast(H,F);
 let z=mm(sc(B,1/sigma),measured.map((x,i)=>[x-g[i]])), U=mm(P,tr(H),F), S=add(cov(P,H,F),I(2),F), q=solve(S,z,F), nis=mm(tr(z),q,F)[0][0];
 if(gravityGate&&nis>5.991464547)return {status:"nis",gauge,nis};
 let K=tr(solve(S,tr(U),F)), dx=mm(K,z,F), ac=dx.slice(6,9), d=dx.slice(0,3), ai=abs?d:add(d,mm(M,ac));
 if(Math.max(norm(ai),norm(ac))>.15)return {status:"limit",gauge,nis};
 let T=add(I(9),sc(mm(K,H,F),-1),F), post=add(cov(P,T,F),mm(K,tr(K),F),F), G=I(9), ca=coeff(ac.flat()), ci=coeff(ai.flat());
 put(G,ci.J,0,0);put(G,ca.J,6,6);if(!abs)put(G,cross(ai,mm(M,ac),d,M,F),0,6);
 if(constrained)constrainReset(G,gr,ca.A,null,M,null,ci.A,abs,F);
 v.P=cov(post,G,F);v.M=mm(mm(ci.A,M),tr(ca.A));v.R=mm(ci.A,R);v.b=v.b.map((y,k)=>F(y+dx[k+3][0]));
 return {status:"accept",gauge,nis,gaugeReset:abs?null:auditReset(G,gr,ca.A,6)}
}
function toAbs(M){let T=I(9);put(T,M,0,6);return T}
function toRel(M){let T=I(9);put(T,sc(M,-1),0,6);return T}
function clone(P,F,abs){let T=Z(12,9);put(T,I(6),abs?0:3,abs?0:3);if(abs){put(T,I(3),6,6);put(T,I(3),9,0)}else{put(T,I(3),3,3);put(T,I(3),6,6);put(T,I(3),9,0)}return cov(P,T,F)}
function promote(P,M,N,F,abs,accept,wrong=false){let T=Z(9,12);put(T,I(6),0,0);if(abs){put(T,I(3),6,accept?9:6)}else if(accept){put(T,M,6,6);put(T,I(3),6,9)}else{put(T,wrong?I(3):N,0,9);put(T,I(3),6,6)}return cov(P,T,F)}
let maxQRelative=0;
function propagate(P,A,B,dt,noise,F,J){let T=I(P.length);put(T,A,0,0);put(T,B,0,3);let p=cov(P,T,F);
 if(rotatedQ){const D=I(3).map((r,i)=>r.map(x=>F(x*noise*noise*dt*(1+.2*i))));const Q=cov(D,cast(J,F),F);maxQRelative=Math.max(maxQRelative,norm(sub(Q,D))/norm(D));for(let i=0;i<3;i++)for(let j=0;j<3;j++)p[i][j]=F(p[i][j]+Q[i][j]);}
 else for(let j=0;j<3;j++)p[j][j]=F(p[j][j]+noise*noise*dt*(1+.2*j));
 for(let j=0;j<3;j++)p[j+3][j+3]=F(p[j+3][j+3]+1e-8*dt);return p}
 // Step-level analytic checks: zero rotation, isotropic axial rotation, anisotropic off-diagonal.
 const checkD=I(3), zeroQ=cov(checkD,coeff([0,0,0]).J);
 if(norm(sub(zeroQ,checkD))!==0)throw Error("zero-angle Q mismatch");
 const angle=.5, expectedSinc=(Math.sin(angle/2)/(angle/2))**2, axial=cov(checkD,coeff([0,0,angle]).J);
 if(Math.abs(axial[0][0]-expectedSinc)>1e-12||Math.abs(axial[1][1]-expectedSinc)>1e-12||Math.abs(axial[2][2]-1)>1e-12)throw Error("isotropic Q mismatch");
 const diag=[[1,0,0],[0,1.2,0],[0,0,1.4]], aniso=cov(diag,coeff([0,0,.1]).J);
 if(Math.abs(aniso[0][1])<.009||aniso[0][1]!==aniso[1][0])throw Error("anisotropic Q offdiag missing");

function logR(R){let v=[(R[2][1]-R[1][2])/2,(R[0][2]-R[2][0])/2,(R[1][0]-R[0][1])/2],a=Math.hypot(...v),c=Math.max(-1,Math.min(1,(R[0][0]+R[1][1]+R[2][2]-1)/2));if(c<0)throw Error("log outside small-angle test domain");return v.map(x=>x*(a<1e-12?1:Math.atan2(a,c)/a))}
const err=(truth,nom)=>logR(mm(truth,tr(nom))).map(x=>-x), vn=v=>Math.hypot(...v), deg=180/Math.PI;

const diagnostic=(()=>{ const n=8, N=4096, sd=[.03,.03,.03,.005,.005,.005,.04,.04], dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0), norm=a=>Math.hypot(...a);
 const I=()=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j)));
 const U=Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>Math.sqrt((j===0?1:2)/n)*Math.cos(Math.PI*(i+.5)*j/n)));
 const chi95=[null,3.841459,5.991465,7.814728,9.487729,11.070498,12.591587,14.067140,15.507313];
 function eig(P){
  let A=P.map(r=>r.slice()), V=I(), rotations=0;
  const scale=Math.max(...A.flat().map(Math.abs));
  for(let sweep=0;sweep<32;sweep++){
   let largest=0;
   for(let p=0;p<n;p++)for(let q=p+1;q<n;q++){
    const b=A[p][q];largest=Math.max(largest,Math.abs(b));if(Math.abs(b)<=scale*1e-15)continue;
    const theta=.5*Math.atan2(2*b,A[q][q]-A[p][p]), c=Math.cos(theta),s=Math.sin(theta),ap=A[p][p],aq=A[q][q];
    A[p][p]=c*c*ap-2*c*s*b+s*s*aq; A[q][q]=s*s*ap+2*c*s*b+c*c*aq;A[p][q]=A[q][p]=0;
    for(let k=0;k<n;k++){if(k!==p&&k!==q){let x=A[k][p],y=A[k][q];A[k][p]=A[p][k]=c*x-s*y;A[k][q]=A[q][k]=s*x+c*y;}let x=V[k][p],y=V[k][q];V[k][p]=c*x-s*y;V[k][q]=s*x+c*y;}
    rotations++;
   }
   if(largest<=scale*1e-14)return {v:V,l:A.map((r,i)=>r[i]),rotations};
  }
  throw Error("Jacobi nonconvergence");
 }
 // Covariance is in physical units; scale by fixed declared units, not by a possibly zero diagonal.
 function prepare(P,expected,fp32){
  if(P.flat().some(x=>!Number.isFinite(x)))throw Error("nonfinite covariance");
  const A=P.map((r,i)=>r.map((v,j)=>v/(sd[i]*sd[j])));
  const {v,l,rotations}=eig(A), tau=Math.max(...l.map(Math.abs))*(fp32?1e-6:1e-12);
  const active=l.map(x=>x>tau), rank=active.filter(Boolean).length;
  const status=l.some(x=>x < -tau)?"invalid_psd":rank!==expected?"rank_unresolved":"ok";
  return {v,l,active,rank,status,tau,rotations};
 }
 function evaluate(a,e){
  if(a.status!=="ok")return {status:a.status};
  const x=e.map((v,i)=>v/sd[i]);let nees=0, null2=0;
  for(let j=0;j<n;j++){let t=dot(a.v.map(r=>r[j]),x);if(a.active[j])nees+=t*t/a.l[j];else null2+=t*t;}
  const nullNorm=Math.sqrt(null2);
  // Illustrative tolerance in normalized coordinates; not a probabilistic threshold.
  return {status:nullNorm>1e-6*(1+norm(x))?"null_violation":a.rank===0?"no_stochastic_dof":"ok",nees,nullNorm};
 }

return {prepare,evaluate,chi95};})();
const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0), cr=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]], unit=a=>a.map(x=>x/vn(a));
function quotient(v,truth,refTruth,bias){
 const ref=mm(tr(v.M),v.R), g=ref.map(r=>r[2]), gt=refTruth.map(r=>r[2]);
 const t1=unit(cr(g,Math.abs(g[0])<.8?[1,0,0]:[0,1,0])),t2=cr(g,t1), w=cr(gt,g), a=vn(w);
 const tilt=w.map(x=>x*(a?Math.atan2(a,dot(gt,g))/a:1));
 const e=[...err(mm(truth,tr(refTruth)),v.M),...bias.map((x,i)=>x-v.b[i]),dot(t1,tilt),dot(t2,tilt)];
 const B=Z(9,8);put(B,I(6),0,0);put(B,t1.map((x,i)=>[x,t2[i]]),6,6);
 return {e,P:cov(v.P,tr(B))};
}
const N=64,hz=200,dt=1/hz,period=20,frames=10,noise=.001,sigma=.003,gs=.004,bt=.01,tilt=.03;
const traces=[]; let rows={},rankRows={},statusCounts={},nisStats={},counts={sequences:0,steps:0,visual:0,gravity:0,visualRejected:0,gravityRejected:0,decisionMismatch:0},maxGauge=0,maxFP32NEES=0;
function record(lag,sensor,r,dof){const s=nisStats[lag+'/'+sensor]??={all:0,sum:0,accepted:0,acceptedSum:0,nisRejected:0,limit:0,dof};if(!Number.isFinite(r.nis))throw Error('nonfinite NIS');s.all++;s.sum+=r.nis;if(r.status==='accept'){s.accepted++;s.acceptedSum+=r.nis;}s.nisRejected+=+(r.status==='nis');s.limit+=+(r.status==='limit');}
for(const lag of [0,8])for(let trial=0;trial<N;trial++){
 let state=(0x87a1cd32^Math.imul(trial+1,0x9e3779b9))>>>0;
 const u=()=>{state=(Math.imul(state,1664525)+1013904223)>>>0;return (state+.5)/4294967296}, gauss=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
 const yaw=.3*gauss(), initial=coeff([tilt*gauss(),tilt*gauss(),0]).A;
 let truth=mm(initial,coeff([0,0,-yaw]).A),refTruth=truth,bias=Array.from({length:3},()=>bt*gauss()),tick=0;
 let P=Z(9,9);for(let j=0;j<3;j++){P[j+3][j+3]=bt*bt;if(j<2)P[j+6][j+6]=tilt*tilt;}
 let branches=[id,f].map(F=>({P:cast(P,F),F,M:I(3),R:I(3),b:[0,0,0],abs:false}));
 const tiltAngle=(A,B)=>{const a=A.map(row=>row[2]),b=B.map(row=>row[2]);return Math.atan2(vn(cr(a,b)),dot(a,b))*deg};
 const trace={lagMs:lag*5,trial,initialTilt:tiltAngle(truth,branches[0].R),frames:[]}; traces.push(trace);
 counts.sequences++;
 function advance(n){for(let j=0;j<n;j++){
  const t=tick*dt,w=[1.2*Math.sin(2*t)+.3,1.1*Math.cos(1.7*t),.8*Math.sin(1.3*t)+.4];
  const wm=w.map((x,k)=>x+bias[k]+noise*Math.sqrt(1+.2*k)/Math.sqrt(dt)*gauss());
  truth=mm(coeff(w.map(x=>x*dt)).A,truth);
  for(const v of branches){const {A,J}=coeff(wm.map((x,k)=>(x-v.b[k])*dt));v.P=propagate(v.P,A,sc(J,-dt),dt,noise,v.F,J);v.M=mm(A,v.M);v.R=mm(A,v.R);counts.steps++;}
  bias=bias.map(x=>x+Math.sqrt(1e-8*dt)*gauss());tick++;
 }}
 for(let frame=0;frame<frames;frame++){
  advance(period-lag);
  const obsTruth=truth,measured=mm(coeff(Array.from({length:3},()=>sigma*gauss())).A,mm(obsTruth,tr(refTruth)));
  for(const v of branches){v.C=v.M;v.P=clone(v.P,v.F,false);v.M=I(3);}
  advance(lag);
  const results=branches.map(v=>{const H=Z(3,12);put(H,sc(I(3),1/sigma),0,9);return update(v.P,cast(H,v.F),err(measured,v.C).map(x=>x/sigma),v.F,v.C,v.M,false,false,mm(tr(v.C),mm(tr(v.M),v.R.map(r=>[r[2]]))).flat());});
  if(results[0].status!==results[1].status)counts.decisionMismatch++;
  for(let i=0;i<2;i++){const v=branches[i],x=results[i],accept=x.status==="accept";v.P=promote(x.P,x.C,x.N,v.F,false,accept);v.M=accept?x.N:mm(x.N,x.C);if(accept){v.R=mm(coeff(x.ai).A,v.R);v.b=v.b.map((y,k)=>v.F(y+x.db[k]));}}
  record(lag,'visual',results[0],3);const accept=results[0].status==="accept";statusCounts['visual/'+results[0].status]=(statusCounts['visual/'+results[0].status]||0)+1;if(accept)refTruth=obsTruth;counts.visual++;counts.visualRejected+=+!accept;
  if(results[0].status!==results[1].status)throw Error("visual decision mismatch: separate reference truth required");
  const measuredG=mm(coeff(Array.from({length:3},()=>gs*gauss())).A,truth).map(r=>r[2]);
  const pre=tiltAngle(truth,branches[0].R); const rr=branches.map(v=>gravity(v,measuredG,gs));
  trace.frames.push({frame:frame+1,nis:rr[0].nis,status:rr[0].status,preTilt:pre,postTilt:tiltAngle(truth,branches[0].R),refTilt:tiltAngle(refTruth,mm(tr(branches[0].M),branches[0].R))});record(lag,'gravity',rr[0],2);statusCounts['gravity/'+rr[0].status]=(statusCounts['gravity/'+rr[0].status]||0)+1;counts.gravity++;counts.gravityRejected+=+(rr[0].status!=="accept");counts.decisionMismatch+=+(rr[0].status!==rr[1].status);
  if(frame!==4&&frame!==9)continue;
  const values=[];
  for(let i=0;i<2;i++){
   const v=branches[i],expected=lag===0&&accept?5:8,q=quotient(v,truth,refTruth,bias);
   const Y=coeff([0,0,-1.2]).A,paired=quotient(v,mm(truth,Y),mm(refTruth,Y),bias);
   maxGauge=Math.max(maxGauge,...q.e.map((x,j)=>Math.abs(x-paired.e[j])));
   const a=diagnostic.prepare(q.P,expected,i===1),b=diagnostic.evaluate(a,q.e),key=[lag*5,(frame+1)/10,i===1?"FP32":"FP64"].join("/");
   const row=rows[key]??={lagMs:lag*5,time:(frame+1)/10,precision:i?"FP32":"FP64",n:0,valid:0,sum:0,dof:0,tail:0,rank5:0,rank8:0,unresolved:0,invalid:0,nullViolation:0,max:0,relativeSq:0,tiltSq:0,biasSq:0};
   if(i===0){const rk=rankRows[key+'/'+expected]??={n:0,valid:0,sum:0,tail:0};rk.n++;if(b.status==='ok'){rk.valid++;rk.sum+=b.nees;rk.tail+=+(b.nees>diagnostic.chi95[expected]);}}
   row.relativeSq+=q.e.slice(0,3).reduce((s,x)=>s+x*x,0);row.biasSq+=q.e.slice(3,6).reduce((s,x)=>s+x*x,0);row.tiltSq+=q.e.slice(6,8).reduce((s,x)=>s+x*x,0);
   row.n++;row.rank5+=+(expected===5);row.rank8+=+(expected===8);
   if(b.status==="ok"){row.valid++;row.sum+=b.nees;row.dof+=expected;row.tail+=+(b.nees>diagnostic.chi95[expected]);row.max=Math.max(row.max,b.nees);values.push(b.nees);}
   else {row.unresolved+=+(b.status==="rank_unresolved");row.invalid+=+(b.status==="invalid_psd");row.nullViolation+=+(b.status==="null_violation");values.push(null);}
  }
  if(values.every(x=>x!==null))maxFP32NEES=Math.max(maxFP32NEES,Math.abs(values[0]-values[1]));
 }
}
if(maxGauge>1e-9||counts.decisionMismatch||Object.values(rows).some(r=>r.n!==N||r.valid+r.unresolved+r.invalid+r.nullViolation!==N))throw Error(JSON.stringify({counts,rows,maxGauge}));
if(Object.values(rows).some(r=>r.valid!==N))throw Error('diagnostic invalid');
if(!visualGate&&Object.values(nisStats).some(s=>s.dof===3&&s.nisRejected))throw Error('visual gate disabled but rejected by NIS');
if(!gravityGate&&Object.values(nisStats).some(s=>s.dof===2&&s.nisRejected))throw Error('gravity gate disabled but rejected by NIS');
if(Object.values(nisStats).some(s=>s.all!==N*frames||s.accepted+s.nisRejected+s.limit!==s.all))throw Error('NIS accounting');
return {traces,visualGate,gravityGate,rotatedQ,maxQRelative,counts,statusCounts,nisStats,rankRows,maxGauge,maxFP32NEES,rows:Object.values(rows).map(r=>({...r,mean:r.valid?r.sum/r.valid:null,expected:r.valid?r.dof/r.valid:null,ratio:r.dof?r.sum/r.dof:null,tailRate:r.valid?r.tail/r.valid:null,relativeRMSEDeg:Math.sqrt(r.relativeSq/r.n)*deg,tiltRMSEDeg:Math.sqrt(r.tiltSq/r.n)*deg,biasRMSE:Math.sqrt(r.biasSq/r.n)}))};

}
const on=run(true,true),off=run(true,false);
function summarize(lag){
 const a=on.traces.filter(x=>x.lagMs===lag),b=off.traces.filter(x=>x.lagMs===lag);
 const last=x=>x.frames[x.frames.length-1], q=(v,p)=>v.slice().sort((x,y)=>x-y)[Math.ceil(p*v.length)-1], rmse=v=>Math.sqrt(v.reduce((s,x)=>s+x*x,0)/v.length);
 const row=t=>{let streak=0,maxStreak=0;for(const f of t.frames){streak=f.status==='nis'?streak+1:0;maxStreak=Math.max(maxStreak,streak)}return {trial:t.trial,initial:t.initialTilt,firstNis:t.frames[0].nis,firstRejected:t.frames[0].status==='nis',maxStreak,rejected:t.frames.filter(f=>f.status==='nis').length,final:last(t).refTilt,current:last(t).postTilt,pairedOff:last(b.find(x=>x.trial===t.trial)).refTilt};};
 const rows=a.map(row),ranked=rows.slice().sort((x,y)=>y.final-x.final),sumSq=rows.reduce((s,x)=>s+x.final*x.final,0);
 const groups=[false,true].map(firstRejected=>{const g=rows.filter(x=>x.firstRejected===firstRejected);return {firstRejected,n:g.length,rmse:rmse(g.map(x=>x.final)),offRMSE:rmse(g.map(x=>x.pairedOff)),maxStreak:Math.max(...g.map(x=>x.maxStreak)),allTen:g.filter(x=>x.maxStreak===10).length}});
 const result={lag,groups,rmse:rmse(rows.map(x=>x.final)),offRMSE:rmse(rows.map(x=>x.pairedOff)),currentRMSE:rmse(rows.map(x=>x.current)),offCurrentRMSE:rmse(b.map(x=>last(x).postTilt)),p50:q(rows.map(x=>x.final),.5),p95:q(rows.map(x=>x.final),.95),offP50:q(rows.map(x=>x.pairedOff),.5),offP95:q(rows.map(x=>x.pairedOff),.95),top3SqShare:ranked.slice(0,3).reduce((s,x)=>s+x.final*x.final,0)/sumSq,top:ranked.slice(0,5),rejectCounts:a[0].frames.map((_,i)=>a.filter(x=>x.frames[i].status==='nis').length),topTrace:a.find(x=>x.trial===ranked[0].trial)};
 const prior=on.rows.find(r=>r.lagMs===lag&&r.time===1&&r.precision==='FP64');
 if(Math.abs(result.rmse-prior.tiltRMSEDeg)>1e-9||groups.reduce((s,x)=>s+x.n,0)!==64||result.rejectCounts.reduce((s,x)=>s+x,0)!==rows.reduce((s,x)=>s+x.rejected,0))throw Error('audit mismatch');
 return result;
}
const output={onCounts:on.counts,offCounts:off.counts,results:[0,40].map(summarize)};
console.log(JSON.stringify(output,null,2));
