'use strict';
// Research 072; synthetic only. Run: node tests/clone_physical_noise_model.js
function run(){
 const z=(n,m=n)=>Array.from({length:n},()=>Array(m).fill(0)), I=()=>z(3).map((r,i)=>r.map((_,j)=>+(i===j))), mul=(a,b)=>a.map(r=>b[0].map((_,j)=>r.reduce((s,v,k)=>s+v*b[k][j],0))), tr=a=>a[0].map((_,j)=>a.map(r=>r[j])), sc=(a,s)=>a.map(r=>r.map(v=>v*s)), X=v=>[[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]];
 const f=Math.fround, add=(a,b)=>f(f(a)+f(b)), prod=(a,b)=>f(f(a)*f(b));
 function poly(t,cs){let a=0;for(let i=cs.length-1;i>=0;i--)a=add(prod(a,t),cs[i]);return a;}
 // Normalized bias-only covariance, theta scaled by 1/dt. Actual blocks:
 // Qtt=sg2*dt*I+sb2*dt^3*T; Qtb=sb2*dt^2*C; Qbb=sb2*dt*I.
 function candidate(v){
  v=v.map(f);const t=v.reduce((s,x)=>add(s,prod(x,x)),0),x=X(v);
  const a=poly(t,[1/6,-1/120,1/5040,-1/362880,1/39916800]),
    b=poly(t,[1/24,-1/720,1/40320,-1/3628800,1/479001600]),
    c=poly(t,[1/60,-1/2520,1/181440,-1/19958400,1/3113510400]);
  const q=z(6);
  for(let i=0;i<3;i++)for(let j=i;j<3;j++){
    const xx=add(prod(v[i],v[j]),i===j?-t:0);
    q[i][j]=q[j][i]=add(i===j?1/3:0,prod(c,xx));
    q[i+3][j+3]=q[j+3][i+3]=+(i===j);
  }
  for(let i=0;i<3;i++)for(let j=0;j<3;j++){
    const xx=add(prod(v[i],v[j]),i===j?-t:0);
    q[i][j+3]=q[j+3][i]=add(add(i===j?-.5:0,prod(a,x[i][j])),-prod(b,xx));
  }return q;
 }
 // Independent integration of the matrix power series B(u)=-sum (-X)^m*u^(m+1)/(m+1)!.
 function ref(v){
  const x=sc(X(v),-1), terms=[sc(I(),-1)];
  for(let m=1;m<15;m++)terms.push(sc(mul(terms[m-1],x),1/(m+1)));
  const q=z(6);
  for(let m=0;m<terms.length;m++){
    for(let i=0;i<3;i++)for(let j=0;j<3;j++)q[i][j+3]+=terms[m][i][j]/(m+2);
    for(let n=0;n<terms.length;n++){
     const p=mul(terms[m],tr(terms[n]));
     for(let i=0;i<3;i++)for(let j=0;j<3;j++)q[i][j]+=p[i][j]/(m+n+3);
    }
  }
  for(let i=0;i<3;i++)for(let j=0;j<3;j++){q[j+3][i]=q[i][j+3];q[i+3][j+3]=+(i===j);}return q;
 }
 function minPivot(q){
   const l=z(6);let min=Infinity;
   for(let i=0;i<6;i++)for(let j=0;j<=i;j++){
    let s=q[i][j];for(let k=0;k<j;k++)s-=l[i][k]*l[j][k];
    if(i===j){min=Math.min(min,s);if(!(s>0))return s;l[i][j]=Math.sqrt(s);}
    else l[i][j]=s/l[j][j];
   }return min;
 }
 const err=(a,b,i0,i1,j0,j1)=>{let d=0,n=0;for(let i=i0;i<i1;i++)for(let j=j0;j<j1;j++){d+=(a[i][j]-b[i][j])**2;n+=b[i][j]**2;}return Math.sqrt(d/n);};
 let seed=72001,rand=()=>{seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296;};
 let count=0,maxT=0,maxC=0,minP=Infinity,zeroT=0,zeroC=0,maxScaled=0,minScaled=Infinity;
 const zero=candidate([0,0,0]);
 for(const angle of [0,1e-5,.001,.01,.05,.1,.25,.5,1]){
  for(let k=0;k<60;k++){
   let v=[2*rand()-1,2*rand()-1,2*rand()-1];const n=Math.hypot(...v);v=v.map(x=>f(x/n*angle));
   const r=ref(v),q=candidate(v);
   maxT=Math.max(maxT,err(q,r,0,3,0,3));maxC=Math.max(maxC,err(q,r,0,3,3,6));minP=Math.min(minP,minPivot(q));
   if(angle===1){zeroT=Math.max(zeroT,err(zero,r,0,3,0,3));zeroC=Math.max(zeroC,err(zero,r,0,3,3,6));}
   // Check physical scale in FP32, normalize back to compare without mixed-unit masking.
   for(const dt of [.001,.005,.01,.1]){
    const sb2=10**(-12+8*rand()), sg2=10**(-12+8*rand());
    const norm=z(6), exact=z(6);
    for(let i=0;i<6;i++)for(let j=0;j<6;j++){
     const scale=sb2*dt**(1+ +(i<3)+ +(j<3));
     const white=i===j&&i<3?sg2*dt:0;
     const physical=add(prod(q[i][j],scale),white);
     norm[i][j]=physical/scale;exact[i][j]=r[i][j]+white/scale;
    }
    maxScaled=Math.max(maxScaled,err(norm,exact,0,6,0,6));minScaled=Math.min(minScaled,minPivot(norm));
   }
   count++;
  }
 }
 if(!(maxT<3e-7&&maxC<3e-7&&minP>.05&&maxScaled<3e-7&&minScaled>.05))throw Error("regression");
 // Zero-rate one-axis exact determinant 1/3-1/4=1/12; midpoint Gram is rank-one.
 if(Math.abs(zero[0][0]-1/3)>2e-8||zero[0][3]!==-.5||zero[3][3]!==1)throw Error("zero-rate");
 return {count,physicalCases:count*4,maxT,maxC,minP,zeroT,zeroC,maxScaled,minScaled,zeroExactDet:1/12,midpointDet:0};
}
console.log(JSON.stringify(run(),null,2));
