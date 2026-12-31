// #252: Closed-loop truth-generated relative rotation and bias feedback.
// Based on #251 at e6ad401061c287dd8545a55a6ed8f732db220bab
// Run: node tests/gyro_nested_closed_loop.js
function experiment(){
const id=x=>x,f=Math.fround,Z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>Z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(r=>r[j])),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((v,l)=>a[i+k][j+l]=v)),sc=(a,s)=>a.map(r=>r.map(x=>x*s)),add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sub=(a,b)=>add(a,sc(b,-1)),norm=a=>Math.hypot(...a.flat()),block=(a,i,j,n,m=n)=>a.slice(i,i+n).map(r=>r.slice(j,j+m)),cast=(a,F)=>a.map(r=>r.map(F));
function mm(a,b,F=id){return a.map(r=>b[0].map((_,j)=>{let s=0;for(let k=0;k<r.length;k++)s=F(s+F(r[k]*b[k][j]));return s}))}
function cov(P,T,F=id){let a=mm(mm(T,P,F),tr(T),F);return a.map((r,i)=>r.map((x,j)=>F(F(x*.5)+F(a[j][i]*.5))))}
function coeff(v){let [x,y,z]=v,K=[[0,-z,y],[z,0,-x],[-y,x,0]],E=I(3),J=I(3),p=I(3),fac=1;for(let k=1;k<=12;k++){p=mm(p,K);fac*=k;E=add(E,sc(p,(-1)**k/fac));J=add(J,sc(p,(-1)**k/(fac*(k+1))));}return {A:E,J}}
function solve(S,B,F){let n=S.length,L=Z(n,n),X=B.map(r=>r.slice());for(let i=0;i<n;i++)for(let j=0;j<=i;j++){let s=S[i][j];for(let k=0;k<j;k++)s=F(s-F(L[i][k]*L[j][k]));if(i===j){if(!(s>0))throw Error("innovation not PD");L[i][j]=F(Math.sqrt(s));}else L[i][j]=F(s/L[j][j]);}for(let c=0;c<B[0].length;c++){for(let i=0;i<n;i++){for(let j=0;j<i;j++)X[i][c]=F(X[i][c]-F(L[i][j]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}for(let i=n-1;i>=0;i--){for(let j=i+1;j<n;j++)X[i][c]=F(X[i][c]-F(L[j][i]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}}return X}
function update(P,H,z,F,C,N,abs,wrong=false){
if(z.some(x=>!Number.isFinite(x)))return {P,C,N,status:"invalid"};
let U=mm(P,tr(H),F),S=add(cov(P,H,F),I(H.length),F),q=solve(S,z.map(x=>[x]),F),nis=z.reduce((s,x,i)=>F(s+F(x*q[i][0])),0);
if(nis>9)return {P,C,N,status:"nis",nis};
let K=tr(solve(S,tr(U),F)),dx=mm(K,z.map(x=>[x]),F),ac=dx.slice(6,9),d=dx.slice(9,12),l=dx.slice(0,3),ao=abs?d:add(d,mm(C,ac)),ai=abs?l:add(l,mm(N,ao)),peak=Math.max(norm(ai),norm(ao),norm(ac));
if(peak>.15)return {P,C,N,status:"limit",nis,peak};
let T=add(I(12),sc(mm(K,H,F),-1),F),post=add(cov(P,T,F),mm(K,tr(K),F),F),G=I(12),ca=coeff(ac.flat()),co=coeff(ao.flat()),ci=coeff(ai.flat()),Cn=mm(mm(co.A,C),tr(ca.A)),Nn=mm(mm(ci.A,N),tr(co.A));
put(G,ci.J,0,0);put(G,ca.J,6,6);put(G,co.J,9,9);
if(!abs&&!wrong){let D=cross(ao,mm(C,ac),d,C,F),L=cross(ai,mm(N,ao),l,N,F);put(G,D,9,6);put(G,L,0,9);put(G,mm(L,C,F),0,6)}
if(wrong){Cn=C;Nn=N}
return {P:cov(post,G,F),C:Cn,N:Nn,status:"accept",nis,peak,ai:ai.flat(),db:dx.slice(3,6).flat()}}
function cross(a,u,delta,M,F){
const skew=v=>{let [x,y,z]=v.flat();return [[0,-z,y],[z,0,-x],[-y,x,0]]};
let X=skew(a),Y=skew(u),E=skew(delta),D=E,p=I(3),sum=sc(E,.5),fac=2;
for(let k=2;k<=8;k++){p=mm(p,Y,F);D=add(mm(X,D,F),mm(E,p,F),F);fac*=k+1;sum=add(sum,sc(D,1/fac),F)}
return mm(mm(coeff(a.flat()).A,sum,F),M,F)}
function toAbs(M){let T=I(9);put(T,M,0,6);return T}
function toRel(M){let T=I(9);put(T,sc(M,-1),0,6);return T}
function clone(P,F,abs){let T=Z(12,9);put(T,I(6),abs?0:3,abs?0:3);if(abs){put(T,I(3),6,6);put(T,I(3),9,0)}else{put(T,I(3),3,3);put(T,I(3),6,6);put(T,I(3),9,0)}return cov(P,T,F)}
function promote(P,M,N,F,abs,accept,wrong=false){let T=Z(9,12);put(T,I(6),0,0);if(abs){put(T,I(3),6,accept?9:6)}else if(accept){put(T,M,6,6);put(T,I(3),6,9)}else{put(T,wrong?I(3):N,0,9);put(T,I(3),6,6)}return cov(P,T,F)}
function propagate(P,A,B,dt,noise,F){let T=I(P.length);put(T,A,0,0);put(T,B,0,3);let p=cov(P,T,F);for(let j=0;j<3;j++){p[j][j]=F(p[j][j]+noise*noise*dt*(1+.2*j));p[j+3][j+3]=F(p[j+3][j+3]+1e-8*dt)}return p}

function logR(R){let v=[(R[2][1]-R[1][2])/2,(R[0][2]-R[2][0])/2,(R[1][0]-R[0][1])/2],a=Math.hypot(...v),c=Math.max(-1,Math.min(1,(R[0][0]+R[1][1]+R[2][2]-1)/2));if(c<0)throw Error("log outside small-angle test domain");return v.map(x=>x*(a<1e-12?1:Math.atan2(a,c)/a))}
const err=(truth,nom)=>logR(mm(truth,tr(nom))).map(x=>-x), vn=v=>Math.hypot(...v), deg=180/Math.PI;
let s={sequences:0,frames:0,steps:0,accept:0,nis:0,invalid:0,limit:0,decisionMismatch:0,maxBiasDifference:0,maxNominalDifferenceDeg:0,maxRelativeLocalFP32:0,maxReferenceMismatch:0,maxGaugeResidualDifference:0,zeroLag:0,zeroLagLost:0,vision2:0,imu2:0,bias2:0,initialBiasNorm:0,byCondition:[]};
for(let hz of [200,1000])for(let lagMs of [0,10,40])for(let spin of [0,1]){
let dt=1/hz,period=hz/10,lag=hz*lagMs/1000,noise=.001,sigma=.003,bias=[.04,-.025,.018],P=Z(9,9),truth=I(3),refTruth=I(3),imu=I(3),tick=0,seed=123456+spin+lagMs*17;
function uniform(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296}
function gaussian(){return Math.sqrt(-2*Math.log(uniform()))*Math.cos(2*Math.PI*uniform())}
for(let j=0;j<3;j++){P[j+3][j+3]=.003;P[j+6][j+6]=.09}
let branches=[{P,F:id,abs:false},{P:cast(P,f),F:f,abs:false},{P:cov(P,toAbs(I(3))),F:id,abs:true}].map(v=>({...v,M:I(3),R:I(3),b:[0,0,0]}));
let local={hz,lagMs,spin,accept:0,vision2:0,imu2:0};s.sequences++;s.initialBiasNorm=vn(bias);
for(let frame=0;frame<60;frame++){
function advance(n){for(let j=0;j<n;j++){
let t=tick*dt,w=spin?[1.2*Math.sin(2*t)+.3,1.1*Math.cos(1.7*t),.8*Math.sin(1.3*t)+.4]:[0,0,0],wm=w.map((x,k)=>x+bias[k]+noise/Math.sqrt(dt)*gaussian());
truth=mm(coeff(w.map(x=>x*dt)).A,truth);imu=mm(coeff(wm.map(x=>x*dt)).A,imu);
for(let v of branches){let {A,J}=coeff(wm.map((x,k)=>(x-v.b[k])*dt));v.P=propagate(v.P,A,sc(J,-dt),dt,noise,v.F);v.M=mm(A,v.M);v.R=mm(A,v.R)}tick++;s.steps++}}
advance(period-lag);
let obsTruth=truth,Ctrue=mm(obsTruth,tr(refTruth)),gauge=coeff([.3,-.2,.1]).A;
s.maxGaugeResidualDifference=Math.max(s.maxGaugeResidualDifference,norm(sub(Ctrue,mm(mm(obsTruth,gauge),tr(mm(refTruth,gauge))))));
let eps=[gaussian()*sigma,gaussian()*sigma,gaussian()*sigma];if(frame%19===7)eps[0]+=.12;
let measured=mm(coeff(eps).A,Ctrue);
for(let v of branches){v.C=v.M;v.P=clone(v.P,v.F,v.abs);v.M=I(3)}
advance(lag);
let results=branches.map(v=>{let H=Z(3,12),W=sc(I(3),1/sigma);put(H,W,0,9);if(v.abs)put(H,sc(mm(W,v.C),-1),0,6);let z=err(measured,v.C).map(x=>x/sigma);if(frame%23===11)z[0]=NaN;return update(v.P,cast(H,v.F),z,v.F,v.C,v.M,v.abs)});
let [a,b,d]=results,accept=a.status==="accept";
if(b.status!==a.status||d.status!==a.status)throw Error(JSON.stringify({hz,lagMs,spin,frame,status:results.map(x=>x.status),nis:results.map(x=>x.nis)}));
if(!accept&&results.some((x,i)=>x.P!==branches[i].P||x.C!==branches[i].C||x.N!==branches[i].M))throw Error("reject mutation");
s[a.status]++;s.frames++;if(accept){local.accept++;refTruth=obsTruth}
for(let i=0;i<branches.length;i++){let v=branches[i],x=results[i];v.P=promote(x.P,x.C,x.N,v.F,v.abs,accept);v.M=accept?x.N:mm(x.N,x.C);if(accept){v.R=mm(coeff(x.ai).A,v.R);v.b=v.b.map((y,k)=>v.F(y+x.db[k]))}}
let [v0,v1,v2]=branches,q=block(v0.P,0,0,6),qf=block(v1.P,0,0,6),ref=cov(v2.P,toRel(v2.M));
s.maxRelativeLocalFP32=Math.max(s.maxRelativeLocalFP32,norm(sub(qf,q))/norm(q));
s.maxReferenceMismatch=Math.max(s.maxReferenceMismatch,norm(sub(ref,v0.P)));
s.maxBiasDifference=Math.max(s.maxBiasDifference,vn(v0.b.map((x,k)=>x-v1.b[k])));
s.maxNominalDifferenceDeg=Math.max(s.maxNominalDifferenceDeg,vn(err(v0.R,v1.R))*deg);
if(accept&&lag===0){s.zeroLag++;if(norm(block(v1.P,0,0,3))!==0||norm(block(v1.P,0,3,3))!==0)s.zeroLagLost++}
let e=vn(err(truth,v1.R))*deg,ei=vn(err(truth,imu))*deg;
local.vision2+=e*e;local.imu2+=ei*ei;s.vision2+=e*e;s.imu2+=ei*ei;
}
let eb=vn(bias.map((x,k)=>x-branches[1].b[k]));s.bias2+=eb*eb;
s.byCondition.push({hz,lagMs,spin,accept:local.accept,visionRMSEDeg:Math.sqrt(local.vision2/60),imuRMSEDeg:Math.sqrt(local.imu2/60),finalBiasError:eb})
}
s.visionRMSEDeg=Math.sqrt(s.vision2/s.frames);s.imuRMSEDeg=Math.sqrt(s.imu2/s.frames);s.finalBiasRMSE=Math.sqrt(s.bias2/s.sequences);
if(s.zeroLagLost||s.maxRelativeLocalFP32>1e-3||s.maxReferenceMismatch>1e-7||s.maxNominalDifferenceDeg>1e-3||s.maxGaugeResidualDifference>1e-9||!s.nis||!s.invalid||!(s.visionRMSEDeg<s.imuRMSEDeg)||!(s.finalBiasRMSE<s.initialBiasNorm))throw Error(JSON.stringify(s));
return s
}
console.log(JSON.stringify(experiment(),null,2));
