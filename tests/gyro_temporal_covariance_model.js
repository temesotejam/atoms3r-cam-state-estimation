"use strict";
// Synthetic model, not firmware. Run: node tests/gyro_temporal_covariance_model.js
function experiment(){
 const f=Math.fround, mat=(n,m=n)=>Array.from({length:n},()=>Array(m).fill(0)), eye=n=>mat(n).map((r,i)=>r.map((_,j)=>+(i===j))), tr=A=>A[0].map((_,j)=>A.map(r=>r[j]));
 let seed=243; const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
 const mul=(A,B,fp=false)=>A.map(r=>B[0].map((_,j)=>r.reduce((s,x,k)=>fp?f(s+f(x*B[k][j])):s+x*B[k][j],0)));
 const add=(A,B)=>A.map((r,i)=>r.map((x,j)=>x+B[i][j]));
 const fro=A=>Math.sqrt(A.reduce((s,r)=>s+r.reduce((t,x)=>t+x*x,0),0));
 const err=(A,B)=>fro(A.map((r,i)=>r.map((x,j)=>x-B[i][j])))/Math.max(fro(B),1e-30);
 const embed=(G,n)=>eye(n).map((r,i)=>r.map((x,j)=>i<3?(j<6?G[i][j]:0):x));
 const dense=(P,G,Q)=>{const n=P.length,F=embed(G,n), R=mul(mul(F,P),tr(F));for(let i=0;i<6;i++)for(let j=0;j<6;j++)R[i][j]+=Q[i][j];return R;};
 // Same structural recurrence as clone_block_propagation.hpp; FP32, no FMA.
 function prop(P,G,Q){
   const n=P.length,R=P.map(r=>r.slice()),W=mul(G,P.slice(0,6),true);
   for(let i=0;i<3;i++)for(let j=i;j<3;j++){let x=0;for(let k=0;k<6;k++)x=f(x+f(W[i][k]*G[j][k]));R[i][j]=R[j][i]=f(x+Q[i][j]);}
   for(let i=0;i<3;i++)for(let j=3;j<n;j++)R[i][j]=R[j][i]=j<6?f(W[i][j]+Q[i][j]):W[i][j];
   for(let i=3;i<6;i++)for(let j=i;j<6;j++)R[i][j]=R[j][i]=f(P[i][j]+Q[i][j]);return R;
 }
 function step(hz){
   const dt=f((.8+.4*rand())/hz),v=Array.from({length:3},()=>f((40*rand()-20)*dt)),t=v.reduce((s,x)=>f(s+f(x*x)),0),a=Math.sqrt(t);
   const sa=t<.01?1-t/6+t*t/120:Math.sin(a)/a, sb=t<.01?.5-t/24+t*t/720:(1-Math.cos(a))/t,sc=t<.01?1/6-t/120+t*t/5040:(a-Math.sin(a))/(t*a);
   const X=[[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]],G=mat(3,6),Q=mat(6);
   const sg2=1e-5,sb2=1e-6,s1=sb2*dt,s2=s1*dt,s3=s2*dt,white=sg2*dt;
   const ca=1/6+t*(-1/120+t*(1/5040+t*(-1/362880+t/39916800))),cb=1/24+t*(-1/720+t*(1/40320+t*(-1/3628800+t/479001600))),cc=1/60+t*(-1/2520+t*(1/181440+t*(-1/19958400+t/3113510400)));
   for(let i=0;i<3;i++)for(let j=0;j<3;j++){const id=+(i===j),xx=v[i]*v[j]-id*t;
    G[i][j]=f(id-sa*X[i][j]+sb*xx);G[i][j+3]=f(-dt*(id-sb*X[i][j]+sc*xx));
    Q[i][j]=f(s3*(id/3+cc*xx)+id*white);Q[i+3][j+3]=f(id*s1);
    Q[i][j+3]=Q[j+3][i]=f(s2*(-.5*id+ca*X[i][j]-cb*xx));
   }
   for(let i=0;i<3;i++)for(let j=i+1;j<3;j++)Q[j][i]=Q[i][j];
   return {G,Q};
 }
 function compose(old,s){return {G:mul(s.G,embed(old.G,6),true),Q:prop(old.Q,s.G,s.Q)};}
 function check(x,msg){if(!x)throw Error(msg);}
 function pd(P){const L=mat(P.length);for(let i=0;i<P.length;i++)for(let j=0;j<=i;j++){let x=P[i][j];for(let k=0;k<j;k++)x-=L[i][k]*L[j][k];if(i===j){if(!(x>0))return false;L[i][j]=Math.sqrt(x);}else L[i][j]=x/L[j][j];}return true;}
 let count=0,steps=0;const rows=[];
 for(const hz of [200,1000])for(const K of [4,8,16])for(const n of [6,9,12]){
   let block=0,seq=0,noise=0,naive=0,wrong=0;
   for(let r=0;r<100;r++){
     const M=mat(n).map(row=>row.map(()=>.01*(rand()-.5))), P=mul(M,tr(M)).map((row,i)=>row.map((x,j)=>f(x+(i===j?1e-5:0))));
     let S={G:eye(6).slice(0,3),Q:mat(6)}, direct=P, ref=P, refQ=mat(6), sumQ=mat(6), rev=[];
     for(let k=0;k<K;k++){const s=step(hz);rev.push(s);S=compose(S,s);direct=prop(direct,s.G,s.Q);ref=dense(ref,s.G,s.Q);refQ=dense(refQ,s.G,s.Q);sumQ=add(sumQ,s.Q);steps++;}
     let R=prop(P,S.G,S.Q);check(pd(R)&&pd(S.Q),"positive definite");block=Math.max(block,err(R,ref));seq=Math.max(seq,err(direct,ref));noise=Math.max(noise,err(S.Q,refQ));naive=Math.max(naive,err(sumQ,refQ));
     let reverse={G:eye(6).slice(0,3),Q:mat(6)};for(const s of rev.reverse())reverse=compose(reverse,s);
     wrong=Math.max(wrong,err(prop(P,reverse.G,reverse.Q),ref));
     for(let i=0;i<n;i++)for(let j=0;j<n;j++){check(R[i][j]===R[j][i],"symmetry");if(i>=3&&j>=3&&(i>=6||j>=6))check(R[i][j]===P[i][j],"frozen clone");}
     check(err(R,ref)<1e-5&&err(S.Q,refQ)<1e-5,"error");count++;
   }
   rows.push({hz,K,n,block,seq,noise,naive,wrong});
 }
 // Midblock covariance correction counterexample: a scalar measurement on first attitude coordinate.
 const P=eye(6).map(r=>r.map(x=>x*.01)),a=step(200),b=step(200);
 function update(P){const d=P[0][0]+.001;return P.map((r,i)=>r.map((x,j)=>x-P[i][0]*P[0][j]/d));}
 const correct=dense(update(dense(P,a.G,a.Q)),b.G,b.Q),late=update(dense(dense(P,a.G,a.Q),b.G,b.Q));
 return {count,steps,rows,midUpdate:err(late,correct)};
}
console.log(JSON.stringify(experiment(),null,2));
