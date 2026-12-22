"use strict";
// Synthetic geometry only; no real image/device tests.
function experiment(){
  const f=145, cx=79.5,cy=59.5,D=180/Math.PI,N=16;
  let seed=39001,checks=0;
  const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
  const assert=(x,s)=>{if(!x)throw Error(s);checks++};
  const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
  function rot(p,w){const t=Math.hypot(...w);if(!t)return p.slice();const k=w.map(v=>v/t),c=Math.cos(t),s=Math.sin(t),d=dot(p,k),q=[k[1]*p[2]-k[2]*p[1],k[2]*p[0]-k[0]*p[2],k[0]*p[1]-k[1]*p[0]];return p.map((v,i)=>c*v+s*q[i]+(1-c)*d*k[i]);}
  function solve(A,b){const n=b.length,M=A.map((a,i)=>[...a,b[i]]);for(let k=0;k<n;k++){let p=k;for(let i=k+1;i<n;i++)if(Math.abs(M[i][k])>Math.abs(M[p][k]))p=i;if(Math.abs(M[p][k])<1e-9)return null;[M[k],M[p]]=[M[p],M[k]];let d=M[k][k];for(let j=k;j<=n;j++)M[k][j]/=d;for(let i=0;i<n;i++)if(i!==k){let m=M[i][k];for(let j=k;j<=n;j++)M[i][j]-=m*M[k][j];}}return M.map(a=>a[n]);}
  function fit(rows,n){const H=Array.from({length:n},()=>Array(n).fill(0)),g=Array(n).fill(0);for(const {j,b} of rows)for(let k=0;k<n;k++){g[k]+=j[k]*b;for(let l=0;l<n;l++)H[k][l]+=j[k]*j[l];}const w=solve(H,g);if(!w)return null;const sigma=w.slice(0,3).map((_,i)=>Math.sqrt(solve(H,Array.from({length:n},(_,j)=>+(i===j)))[i]/12)*D);return {w,sigma};}
  // Predicted frame depths are prescribed, reference rays are obtained by Rpred^-1.
  // Then the full nonidentity predicted rotation is actually applied again.
  function sample(w,t,depth,quant,spread=1,jitter=false){const pred=[.08,-.05,.03],rows=[];for(let i=0;i<N;i++){const x=(40*(i%4-1.5)*spread+(jitter?rnd()-.5:0))/f,y=(30*(Math.floor(i/4)-1.5)*spread+(jitter?rnd()-.5:0))/f,z=depth(i),ref=rot([x*z,y*z,z],pred.map(v=>-v)),p=rot(ref,pred),u=p[0]/p[2],v=p[1]/p[2],q=rot(p,w).map((a,k)=>a+t[k]);let a=f*q[0]/q[2]+cx,b=f*q[1]/q[2]+cy;if(quant){a=Math.round(a-.5)+.5;b=Math.round(b-.5)+.5;}rows.push({j:[-f*u*v,f*(1+u*u),-f*v,f,0,-f*u],b:a-(f*u+cx)},{j:[-f*(1+v*v),f*u*v,f*u,0,f,-f*v],b:b-(f*v+cy)});}return rows;}
  const zero=[0,0,0],one=()=>1,variable=i=>[.5,1,1.5,2][i%4],truth=[.006,-.008,.004];
  const error=(a,w)=>Math.hypot(...w.map((v,i)=>a[i]-v))*D;
  const cases=[["rotation_exact",truth,zero,one,false],["rotation_quantized",truth,zero,one,true],["translation_exact",zero,[.01,0,0],one,false],["translation_quantized",zero,[.01,0,0],one,true],["mixed_exact",truth,[.01,-.005,.01],one,false],["variable_depth",zero,[.01,0,0],variable,true]];
  const result=cases.map(([name,w,t,z,q])=>{const rows=sample(w,t,z,q),a=fit(rows,3),b=fit(rows,6);return {name,rotation_deg:error(a.w,w),joint_deg:error(b.w,w),joint_z_deg:Math.abs(b.w[2]-w[2])*D};});
  assert(result[0].rotation_deg<.02,"exact rotation");
  assert(result[2].rotation_deg>.3 && result[2].joint_deg<1e-8,"exact common-depth translation");
  assert(result[4].joint_deg<.05,"mixed small motion");
  const noise=[1,.5,.25].map(s=>{const rows=sample(zero,zero,one,false,s),a=fit(rows,3),b=fit(rows,6);return {spread:s,rotation_sigma:a.sigma,joint_sigma:b.sigma};});
  assert(noise[0].joint_sigma[0]>5*noise[0].rotation_sigma[0],"rotation observability loss");
  assert(Math.abs(noise[0].joint_sigma[2]-noise[0].rotation_sigma[2])<1e-9,"symmetric optical axis");
  assert(noise[2].joint_sigma[0]>noise[0].joint_sigma[0]*10,"cluster observability");
  const mc=[["pure_rotation",false],["common_depth_translation",true]].map(([name,trans])=>{let a=0,b=0,z=0;const K=400;for(let k=0;k<K;k++){const w=trans?zero:[(rnd()-.5)*.02,(rnd()-.5)*.02,(rnd()-.5)*.02],t=trans?[(rnd()-.5)*.04,(rnd()-.5)*.04,0]:zero,rows=sample(w,t,one,true,1,true),p=fit(rows,3),q=fit(rows,6);a+=error(p.w,w)**2;b+=error(q.w,w)**2;z+=((q.w[2]-w[2])*D)**2;}return {name,K,rotation_rmse:Math.sqrt(a/K),joint_rmse:Math.sqrt(b/K),joint_z_rmse:Math.sqrt(z/K)};});
  assert(mc[0].joint_rmse>mc[0].rotation_rmse,"quantization tradeoff");
  return {result,noise,mc,checks};
}
console.log(JSON.stringify(experiment(), null, 2));
