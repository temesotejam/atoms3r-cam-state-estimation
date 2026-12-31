"use strict";
// #244 extends #243 with singular clone/weak covariance fixtures. Not firmware.
function experiment(){
 const f=Math.fround, mat=(n,m=n)=>Array.from({length:n},()=>Array(m).fill(0)), eye=n=>mat(n).map((r,i)=>r.map((_,j)=>+(i===j))), tr=A=>A[0].map((_,j)=>A.map(r=>r[j]));
 let seed=244; const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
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

 // Independent symmetric Jacobi eigensolver in FP64, normalized by max diagonal.
 function eigenMin(P){
   const scale=Math.max(...P.map((r,i)=>Math.abs(r[i])));
   if(scale===0){check(P.every(r=>r.every(x=>x===0)),"zero diagonal");return 0;}
   const A=P.map(r=>r.map(x=>x/scale)),n=A.length;
   for(let iter=0;iter<100*n*n;iter++){
     let p=0,q=1,m=0;
     for(let i=0;i<n;i++)for(let j=i+1;j<n;j++)if(Math.abs(A[i][j])>m){p=i;q=j;m=Math.abs(A[i][j]);}
     if(m<1e-14)return Math.min(...A.map((r,i)=>r[i]));
     const a=A[p][p],b=A[q][q],c=A[p][q],theta=.5*Math.atan2(2*c,b-a),s=Math.sin(theta),co=Math.cos(theta);
     for(let k=0;k<n;k++)if(k!==p&&k!==q){const u=A[k][p],v=A[k][q];A[k][p]=A[p][k]=co*u-s*v;A[k][q]=A[q][k]=s*u+co*v;}
     A[p][p]=co*co*a-2*s*co*c+s*s*b;A[q][q]=s*s*a+2*s*co*c+co*co*b;A[p][q]=A[q][p]=0;
   }
   throw Error("eigen convergence");
 }
 check(Math.abs(eigenMin([[1,2],[2,1]])+1)<1e-12,"indefinite fixture");
 check(Math.abs(eigenMin([[1,1],[1,1]]))<1e-12,"rank one fixture");
 check(eigenMin([[0,0],[0,0]])===0,"zero fixture");
 let count=0,steps=0,strictInitialReject=0,strictBlockReject=0,strictSeqReject=0,negBlock=0,negSeq=0,negQ=0,minBlock=0,minSeq=0,minQ=0,maxBlock=0,maxSeq=0,maxQ=0,rows=[];
 for(const hz of [200,1000])for(const K of [4,8,16])for(const n of [9,12])for(const weak of [1,1e-4,1e-8])for(const noiseScale of [0,1e-6,1]){
   let localMin=0,localErr=0,strict=0;
   for(let r=0;r<40;r++){
     // Clone exact current attitude; n=12 has two identical clones (stress fixture).
     // Weak factor columns: variance ratio approximately weak, no artificial jitter.
     const M=mat(6).map((row,i)=>row.map((_,j)=>.01*(rand()-.5)*Math.sqrt(j<3?1:weak)));
     const P6=mul(M,tr(M)).map(row=>row.map(f));
     const P=mat(n).map((row,i)=>row.map((_,j)=>P6[i<6?i:(i-6)%3][j<6?j:(j-6)%3]));
     if(!pd(P))strictInitialReject++;
     let S={G:eye(6).slice(0,3),Q:mat(6)},direct=P,ref=P,refQ=mat(6);
     for(let k=0;k<K;k++){const z=step(hz);z.Q=z.Q.map(row=>row.map(x=>f(x*noiseScale)));S=compose(S,z);direct=prop(direct,z.G,z.Q);ref=dense(ref,z.G,z.Q);refQ=dense(refQ,z.G,z.Q);steps++;}
     const R=prop(P,S.G,S.Q), eb=err(R,ref),es=err(direct,ref),eq=err(S.Q,refQ);
     const b=eigenMin(R),d=eigenMin(direct),q=eigenMin(S.Q);
     if(!pd(R)){strictBlockReject++;strict++;}if(!pd(direct))strictSeqReject++;
     if(b<0)negBlock++;if(d<0)negSeq++;if(q<0)negQ++;
     minBlock=Math.min(minBlock,b);minSeq=Math.min(minSeq,d);minQ=Math.min(minQ,q);
     maxBlock=Math.max(maxBlock,eb);maxSeq=Math.max(maxSeq,es);maxQ=Math.max(maxQ,eq);
     localMin=Math.min(localMin,b);localErr=Math.max(localErr,eb);
     check(b>=-2e-6&&d>=-2e-6&&q>=-2e-6,"normalized PSD tolerance");
     check(eb<1e-5&&es<1e-5&&eq<1e-5,"relative error");
     for(let i=0;i<n;i++)for(let j=0;j<n;j++){
       check(R[i][j]===R[j][i],"symmetry");
       if(i>=3&&j>=3&&(i>=6||j>=6))check(R[i][j]===P[i][j],"frozen blocks");
     }
     count++;
   }
   rows.push({hz,K,n,weak,noiseScale,localMin,localErr,strict});
 }
 return {count,steps,strictInitialReject,strictBlockReject,strictSeqReject,negBlock,negSeq,negQ,minBlock,minSeq,minQ,maxBlock,maxSeq,maxQ,rows};
}

console.log(JSON.stringify(experiment(),null,2));
