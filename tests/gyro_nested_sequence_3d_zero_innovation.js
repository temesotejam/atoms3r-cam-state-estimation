// #250: 3D delayed relative covariance sequence, zero innovation on acceptance.
// Run: node tests/gyro_nested_sequence_3d_zero_innovation.js
function experiment(){
const id=x=>x,f=Math.fround,Z=(n,m)=>Array.from({length:n},()=>Array(m).fill(0)),I=n=>Z(n,n).map((r,i)=>r.map((_,j)=>+(i===j))),tr=a=>a[0].map((_,j)=>a.map(r=>r[j])),put=(a,b,i,j)=>b.forEach((r,k)=>r.forEach((v,l)=>a[i+k][j+l]=v)),sc=(a,s)=>a.map(r=>r.map(x=>x*s)),add=(a,b,F=id)=>a.map((r,i)=>r.map((x,j)=>F(x+b[i][j]))),sub=(a,b)=>add(a,sc(b,-1)),norm=a=>Math.hypot(...a.flat()),block=(a,i,j,n,m=n)=>a.slice(i,i+n).map(r=>r.slice(j,j+m)),cast=(a,F)=>a.map(r=>r.map(F));
function mm(a,b,F=id){return a.map(r=>b[0].map((_,j)=>{let s=0;for(let k=0;k<r.length;k++)s=F(s+F(r[k]*b[k][j]));return s}))}
function cov(P,T,F=id){let a=mm(mm(T,P,F),tr(T),F);return a.map((r,i)=>r.map((x,j)=>F(F(x*.5)+F(a[j][i]*.5))))}
function coeff(v){let [x,y,z]=v,K=[[0,-z,y],[z,0,-x],[-y,x,0]],E=I(3),J=I(3),p=I(3),fac=1;for(let k=1;k<=12;k++){p=mm(p,K);fac*=k;E=add(E,sc(p,(-1)**k/fac));J=add(J,sc(p,(-1)**k/(fac*(k+1))));}return {A:E,J}}
function solve(S,B,F){let n=S.length,L=Z(n,n),X=B.map(r=>r.slice());for(let i=0;i<n;i++)for(let j=0;j<=i;j++){let s=S[i][j];for(let k=0;k<j;k++)s=F(s-F(L[i][k]*L[j][k]));if(i===j){if(!(s>0))throw Error("innovation not PD");L[i][j]=F(Math.sqrt(s));}else L[i][j]=F(s/L[j][j]);}for(let c=0;c<B[0].length;c++){for(let i=0;i<n;i++){for(let j=0;j<i;j++)X[i][c]=F(X[i][c]-F(L[i][j]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}for(let i=n-1;i>=0;i--){for(let j=i+1;j<n;j++)X[i][c]=F(X[i][c]-F(L[j][i]*X[j][c]));X[i][c]=F(X[i][c]/L[i][i]);}}return X}
function update(P,H,z,F){if(z.some(x=>!Number.isFinite(x)))return {P,status:"invalid"};let U=mm(P,tr(H),F),S=add(cov(P,H,F),I(H.length),F),q=solve(S,z.map(x=>[x]),F),nis=z.reduce((s,x,i)=>F(s+F(x*q[i][0])),0);if(nis>9)return {P,status:"nis",nis};if(z.some(x=>x!==0))throw Error("nonzero accepted innovation out of scope");let K=tr(solve(S,tr(U),F)),T=add(I(12),sc(mm(K,H,F),-1),F);return {P:add(cov(P,T,F),mm(K,tr(K),F),F),status:"accept",nis}}
function toAbs(M){let T=I(9);put(T,M,0,6);return T}
function toRel(M){let T=I(9);put(T,sc(M,-1),0,6);return T}
function clone(P,F,abs){let T=Z(12,9);put(T,I(6),abs?0:3,abs?0:3);if(abs){put(T,I(3),6,6);put(T,I(3),9,0)}else{put(T,I(3),3,3);put(T,I(3),6,6);put(T,I(3),9,0)}return cov(P,T,F)}
function promote(P,M,N,F,abs,accept,wrong=false){let T=Z(9,12);put(T,I(6),0,0);if(abs){put(T,I(3),6,accept?9:6)}else if(accept){put(T,M,6,6);put(T,I(3),6,9)}else{put(T,wrong?I(3):N,0,9);put(T,I(3),6,6)}return cov(P,T,F)}
function propagate(P,A,B,dt,noise,F){let T=I(P.length);put(T,A,0,0);put(T,B,0,3);let p=cov(P,T,F);for(let j=0;j<3;j++){p[j][j]=F(p[j][j]+noise*noise*dt*(1+.2*j));p[j+3][j+3]=F(p[j+3][j+3]+1e-8*dt)}return p}
let s={sequences:0,frames:0,steps:0,accept:0,nis:0,invalid:0,zeroLag:0,zeroLagLost:0,maxRelativeLocalFP32:0,maxAbsoluteReferenceDifference:0,maxGaugeLocalDifference:0,maxWrongRejectLocalRelative:0,decisionMismatch:0,maxNisRelative:0};
for(let hz of [200,1000])for(let lag of [0,1,10])for(let noise of [1e-5,.005])for(let spin of [0,1]){
let dt=1/hz,period=hz/10, M=coeff([.3,-.2,.1]).A, P=Z(9,9);
for(let j=0;j<3;j++){P[j][j]=1e-5*(j+1);P[j+3][j+3]=1e-4*(j+1);P[j+6][j+6]=.09*(j+1);P[j][j+3]=P[j+3][j]=1e-5}
let pf=cast(P,f),pg=cast(P,f);for(let j=6;j<9;j++)pg[j][j]=f(pg[j][j]+.9);
let pa=cov(P,toAbs(M)), tick=0;s.sequences++;
function advance(n){for(let j=0;j<n;j++){let w=spin?[1.2*Math.sin(.027*tick)+.3,1.1*Math.cos(.021*tick),.8*Math.sin(.013*tick)+.4]:[0,0,0],{A,J}=coeff(w.map(x=>x*dt)),B=sc(J,-dt);
P=propagate(P,A,B,dt,noise,id);pf=propagate(pf,A,B,dt,noise,f);pg=propagate(pg,A,B,dt,noise,f);pa=propagate(pa,A,B,dt,noise,id);M=mm(A,M);tick++;s.steps++}}
for(let frame=0;frame<8;frame++){advance(period-lag);let C=M;P=clone(P,id,false);pf=clone(pf,f,false);pg=clone(pg,f,false);pa=clone(pa,id,true);M=I(3);advance(lag);let N=M,rank=1+frame%3,R=coeff([.21,.34,-.47]).A,H=Z(rank,12),Ha=Z(rank,12),W=sc(R.slice(0,rank),100);put(H,W,0,9);put(Ha,W,0,9);put(Ha,sc(mm(W,C),-1),0,6);
let z=Array(rank).fill(0);if(frame%4===1)z[0]=100;else if(frame%4===3)z[0]=NaN;
let a=update(P,H,z,id),b=update(pf,cast(H,f),z,f),g=update(pg,cast(H,f),z,f),d=update(pa,Ha,z,id);if([b,g,d].some(x=>x.status!==a.status))s.decisionMismatch++;
if(a.status!=="accept"&&[a.P!==P,b.P!==pf,g.P!==pg,d.P!==pa].some(Boolean))throw Error("rejection mutated prior");
if(Number.isFinite(a.nis)&&a.nis>0)s.maxNisRelative=Math.max(s.maxNisRelative,Math.abs(b.nis/a.nis-1));
let accept=a.status==="accept";s[a.status]++;s.frames++;
if(!accept&&spin&&lag){let good=block(promote(a.P,C,N,id,false,false),0,0,3),bad=block(promote(a.P,C,N,id,false,false,true),0,0,3);s.maxWrongRejectLocalRelative=Math.max(s.maxWrongRejectLocalRelative,norm(sub(good,bad))/norm(good))}
P=promote(a.P,C,N,id,false,accept);pf=promote(b.P,C,N,f,false,accept);pg=promote(g.P,C,N,f,false,accept);pa=promote(d.P,C,N,id,true,accept);M=accept?N:mm(N,C);
let q=block(P,0,0,6),qf=block(pf,0,0,6),qg=block(pg,0,0,6),ref=cov(pa,toRel(M));
s.maxRelativeLocalFP32=Math.max(s.maxRelativeLocalFP32,norm(sub(qf,q))/norm(q));
s.maxGaugeLocalDifference=Math.max(s.maxGaugeLocalDifference,norm(sub(qg,qf)));
s.maxAbsoluteReferenceDifference=Math.max(s.maxAbsoluteReferenceDifference,norm(sub(ref,P)));
if(accept&&lag===0){s.zeroLag++;if(norm(block(pf,0,0,3))!==0||norm(block(pf,0,3,3))!==0)s.zeroLagLost++}
}}
if(s.decisionMismatch||s.zeroLagLost||s.maxRelativeLocalFP32>1e-3||s.maxAbsoluteReferenceDifference>1e-9||s.maxGaugeLocalDifference>1e-10||s.maxWrongRejectLocalRelative<1e-6)throw Error(JSON.stringify(s));return s
}
console.log(JSON.stringify(experiment(),null,2));
