// #251: 3D delayed relative covariance sequence, finite injection on acceptance.
// Run: node tests/gyro_nested_sequence_3d_finite.js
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
if(peak>.0015)return {P,C,N,status:"limit",nis,peak};
let T=add(I(12),sc(mm(K,H,F),-1),F),post=add(cov(P,T,F),mm(K,tr(K),F),F),G=I(12),ca=coeff(ac.flat()),co=coeff(ao.flat()),ci=coeff(ai.flat()),Cn=mm(mm(co.A,C),tr(ca.A)),Nn=mm(mm(ci.A,N),tr(co.A));
put(G,ci.J,0,0);put(G,ca.J,6,6);put(G,co.J,9,9);
if(!abs&&!wrong){let D=cross(ao,mm(C,ac),d,C,F),L=cross(ai,mm(N,ao),l,N,F);put(G,D,9,6);put(G,L,0,9);put(G,mm(L,C,F),0,6)}
if(wrong){Cn=C;Nn=N}
return {P:cov(post,G,F),C:Cn,N:Nn,status:"accept",nis,peak}}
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
let s={sequences:0,frames:0,steps:0,accept:0,nis:0,limit:0,invalid:0,zeroLag:0,zeroLagLost:0,maxRelativeLocalFP32:0,maxAbsoluteReferenceDifference:0,maxNominalDifference:0,maxWrongLocalRelative:0,decisionMismatch:0,maxAcceptedAngle:0,maxNisRelative:0};
for(let hz of [200,1000])for(let lag of [0,1,10])for(let noise of [1e-5,.005])for(let spin of [0,1]){
let dt=1/hz,period=hz/10,M0=coeff([.3,-.2,.1]).A,P=Z(9,9);
for(let j=0;j<3;j++){P[j][j]=.002*(j+1);P[j+3][j+3]=.0001*(j+1);P[j+6][j+6]=.09*(j+1);P[j][j+3]=P[j+3][j]=1e-5}
let branches=[{P,M:M0,F:id,abs:false},{P:cast(P,f),M:M0,F:f,abs:false},{P:cov(P,toAbs(M0)),M:M0,F:id,abs:true}],tick=0;s.sequences++;
for(let frame=0;frame<12;frame++){
function advance(n){for(let j=0;j<n;j++){let w=spin?[1.2*Math.sin(.027*tick)+.3,1.1*Math.cos(.021*tick),.8*Math.sin(.013*tick)+.4]:[0,0,0],{A,J}=coeff(w.map(x=>x*dt)),B=sc(J,-dt);for(let v of branches){v.P=propagate(v.P,A,B,dt,noise,v.F);v.M=mm(A,v.M)}tick++;s.steps++}}
advance(period-lag);for(let v of branches){v.C=v.M;v.P=clone(v.P,v.F,v.abs);v.M=I(3)}advance(lag);
let rank=1+frame%3,W=sc(coeff([.21,.34,-.47]).A.slice(0,rank),20),z=Array.from({length:rank},(_,j)=>.12*Math.sin(.7+frame*.4+j*.3));if(frame%6===1)z[0]=100;else if(frame%6===3)z[0]=NaN;else if(frame%6===4)z[0]=2.5;
let results=branches.map(v=>{let H=Z(rank,12);put(H,W,0,9);if(v.abs)put(H,sc(mm(W,v.C),-1),0,6);return update(v.P,cast(H,v.F),z,v.F,v.C,v.M,v.abs)}),a=results[0],b=results[1],d=results[2],accept=a.status==="accept";
if([b,d].some(x=>x.status!==a.status))s.decisionMismatch++;
if(!accept&&results.some((x,i)=>x.P!==branches[i].P||x.C!==branches[i].C||x.N!==branches[i].M))throw Error("rejection mutated prior");
if(Number.isFinite(a.nis)&&a.nis>0)s.maxNisRelative=Math.max(s.maxNisRelative,Math.abs(b.nis/a.nis-1));
s[a.status]++;s.frames++;
if(accept){s.maxAcceptedAngle=Math.max(s.maxAcceptedAngle,a.peak);let v=branches[0],H=Z(rank,12);put(H,W,0,9);let bad=update(v.P,H,z,id,v.C,v.M,false,true),goodLocal=block(promote(a.P,a.C,a.N,id,false,true),0,0,6),badLocal=block(promote(bad.P,bad.C,bad.N,id,false,true),0,0,6);s.maxWrongLocalRelative=Math.max(s.maxWrongLocalRelative,norm(sub(goodLocal,badLocal))/norm(goodLocal))}
for(let i=0;i<3;i++){let v=branches[i],x=results[i];v.P=promote(x.P,x.C,x.N,v.F,v.abs,accept);v.M=accept?x.N:mm(x.N,x.C)}
let [v0,v1,v2]=branches,q=block(v0.P,0,0,6),qf=block(v1.P,0,0,6),ref=cov(v2.P,toRel(v2.M));
s.maxRelativeLocalFP32=Math.max(s.maxRelativeLocalFP32,norm(sub(qf,q))/norm(q));s.maxAbsoluteReferenceDifference=Math.max(s.maxAbsoluteReferenceDifference,norm(sub(ref,v0.P)));s.maxNominalDifference=Math.max(s.maxNominalDifference,norm(sub(v0.M,v2.M)));
if(accept&&lag===0){s.zeroLag++;if(norm(block(v1.P,0,0,3))!==0||norm(block(v1.P,0,3,3))!==0)s.zeroLagLost++}
}}
if(s.decisionMismatch||s.zeroLagLost||s.maxRelativeLocalFP32>1e-3||s.maxAbsoluteReferenceDifference>1e-8||s.maxNominalDifference>1e-8||s.maxWrongLocalRelative<1e-6||!s.limit||!s.accept)throw Error(JSON.stringify(s));return s
}
console.log(JSON.stringify(experiment(),null,2));
