// #257: independent gauge variance split, fork of #256 at 2f38f6926d140253887ae61f39ec21c430436de0. Not production.
// Based on #252 at 3cae8c3929cba517fb6897152f10ad6e9be9ccb7.
// Run: node tests/gyro_nested_gauge_split.js
// Exploratory: original #252 numeric limits are reported separately; do not treat as passed.
function experiment(split){
const constrained=true; // identical constrained reset in both arms
const id=x=>x,f=Math.fround,Z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>Z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(r=>r[j])),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((v,l)=>a[i+k][j+l]=v)),sc=(a,s)=>a.map(r=>r.map(x=>x*s)),add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sub=(a,b)=>add(a,sc(b,-1)),norm=a=>Math.hypot(...a.flat()),block=(a,i,j,n,m=n)=>a.slice(i,i+n).map(r=>r.slice(j,j+m)),cast=(a,F)=>a.map(r=>r.map(F));
function mm(a,b,F=id){return a.map(r=>b[0].map((_,j)=>{let s=0;for(let k=0;k<r.length;k++)s=F(s+F(r[k]*b[k][j]));return s}))}
function cov(P,T,F=id){let a=mm(mm(T,P,F),tr(T),F);return a.map((r,i)=>r.map((x,j)=>F(F(x*.5)+F(a[j][i]*.5))))}
function coeff(v){let [x,y,z]=v,K=[[0,-z,y],[z,0,-x],[-y,x,0]],E=I(3),J=I(3),p=I(3),fac=1;for(let k=1;k<=12;k++){p=mm(p,K);fac*=k;E=add(E,sc(p,(-1)**k/fac));J=add(J,sc(p,(-1)**k/(fac*(k+1))));}return {A:E,J}}
function solve(S,B,F){let n=S.length,L=Z(n,n),X=B.map(r=>r.slice());for(let i=0;i<n;i++)for(let j=0;j<=i;j++){let s=S[i][j];for(let k=0;k<j;k++)s=F(s-F(L[i][k]*L[j][k]));if(i===j){if(!(s>0))throw Error("innovation not PD");L[i][j]=F(Math.sqrt(s));}else L[i][j]=F(s/L[j][j]);}for(let c=0;c<B[0].length;c++){for(let i=0;i<n;i++){for(let j=0;j<i;j++)X[i][c]=F(X[i][c]-F(L[i][j]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}for(let i=n-1;i>=0;i--){for(let j=i+1;j<n;j++)X[i][c]=F(X[i][c]-F(L[j][i]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}}return X}
function update(P,H,z,F,C,N,abs,wrong=false,gr=null){
if(z.some(x=>!Number.isFinite(x)))return {P,C,N,status:"invalid"};
let U=mm(P,tr(H),F),S=add(cov(P,H,F),I(H.length),F),q=solve(S,z.map(x=>[x]),F),nis=z.reduce((s,x,i)=>F(s+F(x*q[i][0])),0);
if(nis>9)return {P,C,N,status:"nis",nis};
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
 if(nis>5.991464547)return {status:"nis",gauge,nis};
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
function propagate(P,A,B,dt,noise,F){let T=I(P.length);put(T,A,0,0);put(T,B,0,3);let p=cov(P,T,F);for(let j=0;j<3;j++){p[j][j]=F(p[j][j]+noise*noise*dt*(1+.2*j));p[j+3][j+3]=F(p[j+3][j+3]+1e-8*dt)}return p}

function logR(R){let v=[(R[2][1]-R[1][2])/2,(R[0][2]-R[2][0])/2,(R[1][0]-R[0][1])/2],a=Math.hypot(...v),c=Math.max(-1,Math.min(1,(R[0][0]+R[1][1]+R[2][2]-1)/2));if(c<0)throw Error("log outside small-angle test domain");return v.map(x=>x*(a<1e-12?1:Math.atan2(a,c)/a))}
const err=(truth,nom)=>logR(mm(truth,tr(nom))).map(x=>-x), vn=v=>Math.hypot(...v), deg=180/Math.PI;
let s={sequences:0,frames:0,steps:0,accept:0,nis:0,invalid:0,limit:0,decisionMismatch:0,maxBiasDifference:0,maxNominalDifferenceDeg:0,maxRelativeLocalFP32:0,maxReferenceMismatch:0,maxGaugeResidualDifference:0,zeroLag:0,zeroLagLost:0,vision2:0,imu2:0,bias2:0,initialBiasNorm:0,byCondition:[]};
s.maxResetFP32=0;
let trace=[];
s.gravity={accept:0,nis:0,limit:0,maxGauge:0,maxNisDiff:0};
for(let seed of [0,1])for(let prior of [.09,1e-6])for(let mode of [0,1])for(let hz of [200])for(let lagMs of [0,40])for(let spin of [0,1]){
if(seed===1&&(mode===0||lagMs!==0))continue;
let dt=1/hz,period=hz/10,lag=hz*lagMs/1000,noise=.001,sigma=.003,bias=[.04,-.025,.018],P=Z(9,9),truth=I(3),refTruth=I(3),imu=I(3),tick=0,seeds=[123456+spin+seed*10007,654321+spin+seed*10009,20270101+spin+seed*10037];
function uniform(k){seeds[k]=(Math.imul(seeds[k],1664525)+1013904223)>>>0;return (seeds[k]+.5)/4294967296}
function gaussian(k=0){return Math.sqrt(-2*Math.log(uniform(k)))*Math.cos(2*Math.PI*uniform(k))}
for(let j=0;j<3;j++){P[j+3][j+3]=.003;P[j+6][j+6]=j===2?(split?0:prior):.09}
let branches=[{P,F:id,abs:false},{P:cast(P,f),F:f,abs:false},{P:cov(P,toAbs(I(3))),F:id,abs:true}].map(v=>({...v,M:I(3),R:I(3),b:[0,0,0]}));
let samples=[],local={seed,prior,mode,hz,lagMs,spin,resetVisual:0,resetGravity:0,resetVisualLocal:0,resetGravityLocal:0,resetVisualOther:0,yaw2:0,accept:0,vision2:0,imu2:0,tilt2:0,gravityAccept:0,gravityNis:0,gravityLimit:0,maxLocalFP32:0,maxNominalFP32Deg:0};s.sequences++;s.initialBiasNorm=vn(bias);
for(let frame=0;frame<60;frame++){
function advance(n){for(let j=0;j<n;j++){
let t=tick*dt,w=spin?[1.2*Math.sin(2*t)+.3,1.1*Math.cos(1.7*t),.8*Math.sin(1.3*t)+.4]:[0,0,0],wm=w.map((x,k)=>x+bias[k]+noise/Math.sqrt(dt)*gaussian());
truth=mm(coeff(w.map(x=>x*dt)).A,truth);imu=mm(coeff(wm.map(x=>x*dt)).A,imu);
for(let v of branches){let {A,J}=coeff(wm.map((x,k)=>(x-v.b[k])*dt));v.P=propagate(v.P,A,sc(J,-dt),dt,noise,v.F);v.M=mm(A,v.M);v.R=mm(A,v.R)}tick++;s.steps++}}
advance(period-lag);
let obsTruth=truth,Ctrue=mm(obsTruth,tr(refTruth)),gauge=coeff([.3,-.2,.1]).A;
s.maxGaugeResidualDifference=Math.max(s.maxGaugeResidualDifference,norm(sub(Ctrue,mm(mm(obsTruth,gauge),tr(mm(refTruth,gauge))))));
let eps=[gaussian(1)*sigma,gaussian(1)*sigma,gaussian(1)*sigma];if(frame%19===7)eps[0]+=.12;
let measured=mm(coeff(eps).A,Ctrue);
for(let v of branches){v.C=v.M;v.P=clone(v.P,v.F,v.abs);v.M=I(3)}
advance(lag);
let results=branches.map(v=>{let H=Z(3,12),W=sc(I(3),1/sigma);put(H,W,0,9);if(v.abs)put(H,sc(mm(W,v.C),-1),0,6);let z=err(measured,v.C).map(x=>x/sigma);if(frame%23===11)z[0]=NaN;return update(v.P,cast(H,v.F),z,v.F,v.C,v.M,v.abs,false,mm(tr(v.C),mm(tr(v.M),v.R.map(row=>[row[2]]))).flat())});
let [a,b,d]=results;if(b.gaugeReset)s.maxResetFP32=Math.max(s.maxResetFP32,b.gaugeReset.total);let accept=a.status==="accept";if(a.gaugeReset){local.resetVisual=Math.max(local.resetVisual,a.gaugeReset.total);local.resetVisualLocal=Math.max(local.resetVisualLocal,a.gaugeReset.local);local.resetVisualOther=Math.max(local.resetVisualOther,a.gaugeReset.other)}
if(b.status!==a.status||d.status!==a.status)throw Error(JSON.stringify({hz,lagMs,spin,frame,status:results.map(x=>x.status),nis:results.map(x=>x.nis)}));
if(!accept&&results.some((x,i)=>x.P!==branches[i].P||x.C!==branches[i].C||x.N!==branches[i].M))throw Error("reject mutation");
s[a.status]++;s.frames++;if(accept){local.accept++;refTruth=obsTruth}
for(let i=0;i<branches.length;i++){let v=branches[i],x=results[i];v.P=promote(x.P,x.C,x.N,v.F,v.abs,accept);v.M=accept?x.N:mm(x.N,x.C);if(accept){v.R=mm(coeff(x.ai).A,v.R);v.b=v.b.map((y,k)=>v.F(y+x.db[k]))}}
if(mode){
 let gs=.004, epsg=[gaussian(2)*gs,gaussian(2)*gs,gaussian(2)*gs], measuredG=mm(coeff(epsg).A,truth).map(row=>row[2]);
 let rr=branches.map(v=>gravity(v,measuredG,gs));
 if(rr.some(x=>x.status!==rr[0].status))throw Error("gravity decision mismatch "+JSON.stringify({mode,hz,lagMs,spin,frame,rr}));
 if(rr[1].gaugeReset)s.maxResetFP32=Math.max(s.maxResetFP32,rr[1].gaugeReset.total);
 if(rr[0].gaugeReset){local.resetGravity=Math.max(local.resetGravity,rr[0].gaugeReset.total);local.resetGravityLocal=Math.max(local.resetGravityLocal,rr[0].gaugeReset.local)}
 s.gravity[rr[0].status]++;local["gravity"+({accept:"Accept",nis:"Nis",limit:"Limit"}[rr[0].status])]++;
 s.gravity.maxGauge=Math.max(s.gravity.maxGauge,...rr.map(x=>x.gauge));
 s.gravity.maxNisDiff=Math.max(s.gravity.maxNisDiff,...rr.map(x=>Math.abs(x.nis-rr[0].nis)));
}
let gt=truth.map(row=>row[2]), ge=branches[1].R.map(row=>row[2]), tilt=Math.acos(Math.max(-1,Math.min(1,gt.reduce((q,x,j)=>q+x*ge[j],0))))*deg;local.tilt2+=tilt*tilt;
let [v0,v1,v2]=branches;
// Gauge variance is metadata (prior), never materialized for filtering in the split arm.
// Reconstruct only for an FP64 audit against the dense arm.
let gn=Z(9,1);put(gn,mm(tr(v0.M),v0.R.map(row=>[row[2]])),6,0);
let full=split?add(v0.P,sc(mm(gn,tr(gn)),prior)):v0.P;
trace.push({key:[seed,prior,mode,hz,lagMs,spin,frame].join('/'),status:a.status,gravity:mode?local.gravityAccept:0,P:full.flat(),R:v0.R.flat(),b:v0.b.slice()});
let q=block(v0.P,0,0,6),qf=block(v1.P,0,0,6),ref=cov(v2.P,toRel(v2.M));
local.maxLocalFP32=Math.max(local.maxLocalFP32,norm(sub(qf,q))/norm(q));s.maxRelativeLocalFP32=Math.max(s.maxRelativeLocalFP32,local.maxLocalFP32);
s.maxReferenceMismatch=Math.max(s.maxReferenceMismatch,norm(sub(ref,v0.P)));
s.maxBiasDifference=Math.max(s.maxBiasDifference,vn(v0.b.map((x,k)=>x-v1.b[k])));
local.maxNominalFP32Deg=Math.max(local.maxNominalFP32Deg,vn(err(v0.R,v1.R))*deg);s.maxNominalDifferenceDeg=Math.max(s.maxNominalDifferenceDeg,local.maxNominalFP32Deg);
if(accept&&lag===0){s.zeroLag++;if(norm(block(v1.P,0,0,3))!==0||norm(block(v1.P,0,3,3))!==0)s.zeroLagLost++}
let e=vn(err(truth,v1.R))*deg,ei=vn(err(truth,imu))*deg;
let E=mm(tr(v1.R),truth), A=E[0][0]+E[1][1], B=E[1][0]-E[0][1], yaw=Math.atan2(B,A);
samples.push({truth,est:v1.R,A,B,yaw});local.yaw2+=(yaw*deg)**2;
local.vision2+=e*e;local.imu2+=ei*ei;s.vision2+=e*e;s.imu2+=ei*ei;
}
let eb=vn(bias.map((x,k)=>x-branches[1].b[k]));s.bias2+=eb*eb;
// One fixed global yaw alignment per complete trajectory; not per-frame alignment.
let theta=Math.atan2(samples.reduce((a,v)=>a+v.B,0),samples.reduce((a,v)=>a+v.A,0));
let Y=coeff([0,0,-theta]).A;
let aligned2=samples.reduce((a,v)=>a+(vn(err(v.truth,mm(v.est,Y)))*deg)**2,0);
let perFrame2=samples.reduce((a,v)=>a+(vn(err(v.truth,mm(v.est,coeff([0,0,-v.yaw]).A)))*deg)**2,0);
let yawSpan=(samples.at(-1).yaw-samples[0].yaw)*deg;
s.byCondition.push({...local,aligned2,perFrame2,alignmentDeg:theta*deg,yawSpan,visionRMSEDeg:Math.sqrt(local.vision2/60),tiltRMSEDeg:Math.sqrt(local.tilt2/60),imuRMSEDeg:Math.sqrt(local.imu2/60),finalBiasError:eb})
}
s.visionRMSEDeg=Math.sqrt(s.vision2/s.frames);s.imuRMSEDeg=Math.sqrt(s.imu2/s.frames);s.finalBiasRMSE=Math.sqrt(s.bias2/s.sequences);
s.groups=[];
for(let seed of [0,1])for(let prior of [.09,1e-6])for(let mode of [0,1]){
 const rows=s.byCondition.filter(v=>v.seed===seed&&v.prior===prior&&v.mode===mode), n=rows.length;if(!n)continue;
 const rms=k=>Math.sqrt(rows.reduce((a,v)=>a+v[k],0)/(n*60)), max=k=>Math.max(...rows.map(v=>v[k]));
 s.groups.push({seed,prior,mode,n,pose:rms('vision2'),tilt:rms('tilt2'),yaw:rms('yaw2'),aligned:rms('aligned2'),perFrame:rms('perFrame2'),yawSpan:Math.max(...rows.map(v=>Math.abs(v.yawSpan))),resetVisual:max('resetVisual'),resetGravity:max('resetGravity'),resetVisualLocal:max('resetVisualLocal'),resetGravityLocal:max('resetGravityLocal'),resetVisualOther:max('resetVisualOther'),maxLocalFP32:max('maxLocalFP32'),maxNominalFP32Deg:max('maxNominalFP32Deg')});
}
if(s.byCondition.some(v=>Math.abs(v.perFrame2-v.tilt2)>1e-5))throw Error('per-frame yaw alignment != tilt');
s.originalLimits={covariance:s.maxRelativeLocalFP32<=1e-3,nominal:s.maxNominalDifferenceDeg<=1e-3};
if(s.zeroLagLost||s.maxReferenceMismatch>1e-7||s.maxGaugeResidualDifference>1e-9||s.gravity.maxGauge>1e-10||!s.gravity.accept)throw Error(JSON.stringify(s));
// A failure of originalLimits is a negative result, NOT a pass. Diagnostic runs to completion.
return {summary:s,trace}
}
function run(){
 const dense=experiment(false),split=experiment(true);
 const maxGauge=s=>Math.max(...s.groups.flatMap(g=>[g.resetVisual,g.resetGravity]));
 let audit={frames:0,statusMismatch:0,maxFullCovAbs:0,maxRotationMatrixAbs:0,maxBiasAbs:0};
 const diff=(a,b)=>Math.max(...a.map((x,i)=>Math.abs(x-b[i])));
 if(dense.trace.length!==split.trace.length)throw Error("trace length");
 for(let i=0;i<dense.trace.length;i++){
  const a=dense.trace[i],b=split.trace[i];
  if(a.key!==b.key)throw Error("trace key");
  audit.frames++;
  if(a.status!==b.status||a.gravity!==b.gravity)audit.statusMismatch++;
  audit.maxFullCovAbs=Math.max(audit.maxFullCovAbs,diff(a.P,b.P));
  audit.maxRotationMatrixAbs=Math.max(audit.maxRotationMatrixAbs,diff(a.R,b.R));
  audit.maxBiasAbs=Math.max(audit.maxBiasAbs,diff(a.b,b.b));
 }
 if(audit.statusMismatch||audit.maxFullCovAbs>1e-8||audit.maxRotationMatrixAbs>1e-8||audit.maxBiasAbs>1e-8||maxGauge(split.summary)>1e-12)throw Error(JSON.stringify(audit));
 return {dense:dense.summary,split:split.summary,audit};
}
console.log(JSON.stringify(run(),null,2));
