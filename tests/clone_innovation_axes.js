"use strict";
// Reproducible double-precision host experiment; no dependencies.
function experiment(){
  let seed=0x87c03a19,checks=0;
  const rand=()=>{seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;return (seed>>>0)/4294967296;};
  const assert=(ok)=>{checks++;if(!ok)throw Error("check "+checks);};
  const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0);
  const tr=A=>A[0].map((_,i)=>A.map(r=>r[i]));
  const mul=(A,B)=>{let T=tr(B);return A.map(r=>T.map(c=>dot(r,c)));};
  const mv=(A,x)=>A.map(r=>dot(r,x));
  const eye=n=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j)));
  const norm=a=>Math.sqrt(dot(a,a));
  const rot=(n,i,j,t)=>{let A=eye(n);A[i][i]=A[j][j]=Math.cos(t);A[i][j]=-Math.sin(t);A[j][i]=Math.sin(t);return A;};
  const rndrot=n=>n===1?[[rand()<.5?-1:1]]:n===2?rot(2,0,1,rand()*6.28):mul(mul(rot(3,0,1,rand()*6.28),rot(3,1,2,rand()*6.28)),rot(3,0,2,rand()*6.28));
  const addI=A=>A.map((r,i)=>r.map((x,j)=>x+(i===j?1:0)));
  // Diagnostic reference only: double Gram/Cholesky; do not port as-is to FP32.
  function physical(B,z,S,a){
    const r=B.length,G=mul(B,tr(B)),L=eye(r).map(v=>v.map(()=>0));
    const scale=Math.max(...G.map((v,i)=>v[i]));
    for(let i=0;i<r;i++)for(let j=0;j<=i;j++){
      let x=G[i][j];for(let k=0;k<j;k++)x-=L[i][k]*L[j][k];
      if(i===j){if(!(x>1e-12*scale))return null;L[i][j]=Math.sqrt(x);}
      else L[i][j]=x/L[j][j];
    }
    let w=mv(B,a);
    for(let i=0;i<r;i++){for(let j=0;j<i;j++)w[i]-=L[i][j]*w[j];w[i]/=L[i][i];}
    for(let i=r-1;i>=0;i--){for(let j=i+1;j<r;j++)w[i]-=L[j][i]*w[j];w[i]/=L[i][i];}
    if(norm(mv(tr(B),w).map((x,i)=>x-a[i]))>1e-8||norm(w)>.2)return null;
    const variance=dot(w,mv(S,w));
    if(!(variance>0&&Number.isFinite(variance)))return null;
    return dot(w,z)/Math.sqrt(variance);
  }
  let maxRef=0,maxMix=0,valid=0,rejected=0;
  for(let r=1;r<=3;r++)for(let trial=0;trial<600;trial++){
    const O=rndrot(r),V=r===1?eye(3):r===2?rot(3,0,1,rand()*6.28):rndrot(3);
    const d=Array.from({length:r},()=>10**(1+2*rand()));
    const B=mul(O,V.slice(0,r).map((v,i)=>v.map(x=>x*d[i])));
    const C=rndrot(3),D=rndrot(3),DC=mul(D,C);
    const J=DC.map((v,i)=>v.concat(C[i].map(x=>-x)));
    const H=mul(B,J);
    // PSD correlated clone covariance, independent of row-space representation.
    const F=Array.from({length:6},()=>Array.from({length:6},()=>.03*(2*rand()-1)));
    const P=mul(F,tr(F)),S=addI(mul(mul(H,P),tr(H)));
    const z=Array.from({length:r},()=>4*rand()-2),M=rndrot(r);
    const B2=mul(M,B),z2=mv(M,z),S2=mul(mul(M,S),tr(M));
    for(let j=0;j<3;j++){
      const a=eye(3)[j],x=physical(B,z,S,a),y=physical(B2,z2,S2,a);
      if(j>=r){assert(x===null&&y===null);rejected++;continue;}
      assert(x!==null&&y!==null);
      // Independent known factor reference, not Gram inversion.
      const w=mv(O,mv(V,a).slice(0,r).map((v,i)=>v/d[i]));
      const g=mv(tr(J),a);
      const ref=dot(w,z)/Math.sqrt(dot(g,mv(P,g))+dot(w,w));
      maxRef=Math.max(maxRef,Math.abs(x-ref));
      maxMix=Math.max(maxMix,Math.abs(x-y));
      assert(Math.abs(x-ref)<1e-8&&Math.abs(x-y)<1e-8);valid++;
    }
  }
  assert(physical([[10,0,0]],[1],[[1]],[0,1,0])===null);
  assert(physical([[.1,0,0]],[1],[[1]],[1,0,0])===null);
  assert(physical([[10,0,0],[10,0,0]],[1,1],eye(2),[1,0,0])===null);
  assert(physical([[10,10,0]],[1],[[1]],[1,0,0])===null);
  assert(physical([[10,10,0]],[1],[[1]],[Math.SQRT1_2,Math.SQRT1_2,0])!==null);
  // QR row sign changes are arbitrary: a shared-frame difference has negative lag.
  const a=[],b=[],c=[];let prev=2*rand()-1;
  for(let k=0;k<10000;k++){
    const e=2*rand()-1,z=e-prev;prev=e;const s=k%2?-1:1;
    a.push(z);b.push(s*z);c.push(physical([[10*s,0,0]],[s*z],[[1]],[1,0,0]));
  }
  function rho(v){const x=v.slice(0,-1),y=v.slice(1),mx=x.reduce((s,t)=>s+t,0)/x.length,my=y.reduce((s,t)=>s+t,0)/y.length;
    const dx=x.map(t=>t-mx),dy=y.map(t=>t-my);return dot(dx,dy)/Math.sqrt(dot(dx,dx)*dot(dy,dy));}
  const raw=rho(a),flipped=rho(b),correct=rho(c);
  assert(raw<-.45&&flipped>.45&&Math.abs(raw-correct)<1e-12);
  return {checks,valid,rejected,maxRef,maxMix,raw,flipped,correct};
}
console.log(JSON.stringify(experiment(), null, 2));
