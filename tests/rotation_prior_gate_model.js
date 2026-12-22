"use strict";
function experiment(){
  "use strict";
  // Synthetic geometry. No real images or device tests.
  const f=145,cx=79.5,cy=59.5,D=180/Math.PI,sigma=1/Math.sqrt(12),prior=.12/D,threshold=49.588; // chi-square 29 df, 99%
  let seed=40001,checks=0;
  const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
  const normal=()=>Math.sqrt(-2*Math.log(Math.max(rnd(),1e-12)))*Math.cos(2*Math.PI*rnd());
  const assert=(ok,msg)=>{if(!ok)throw Error(msg);checks++};
  const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0);
  const norm=a=>Math.hypot(...a);
  const zero=[0,0,0];
  function rot(p,w){const a=norm(w);if(!a)return p.slice();const k=w.map(v=>v/a),c=Math.cos(a),s=Math.sin(a),d=dot(p,k),q=[k[1]*p[2]-k[2]*p[1],k[2]*p[0]-k[0]*p[2],k[0]*p[1]-k[1]*p[0]];return p.map((v,i)=>c*v+s*q[i]+(1-c)*d*k[i]);}
  function solve(A,b){const n=b.length,M=A.map((r,i)=>[...r,b[i]]);for(let k=0;k<n;k++){let p=k;for(let i=k+1;i<n;i++)if(Math.abs(M[i][k])>Math.abs(M[p][k]))p=i;if(Math.abs(M[p][k])<1e-9)throw Error("singular");[M[k],M[p]]=[M[p],M[k]];const d=M[k][k];for(let j=k;j<=n;j++)M[k][j]/=d;for(let i=0;i<n;i++)if(i!==k){const m=M[i][k];for(let j=k;j<=n;j++)M[i][j]-=m*M[k][j];}}return M.map(r=>r[n]);}
  function fit(rows,n,p=0){const H=Array.from({length:n},()=>Array(n).fill(0)),g=Array(n).fill(0);for(const {j,b} of rows)for(let i=0;i<n;i++){g[i]+=j[i]*b/sigma**2;for(let k=0;k<n;k++)H[i][k]+=j[i]*j[k]/sigma**2;}if(p)for(let i=0;i<3;i++)H[i][i]+=1/p**2;const w=solve(H,g);const cost=rows.reduce((s,r)=>s+(r.b-dot(w,r.j))**2/sigma**2,0)+(p?dot(w.slice(0,3),w.slice(0,3))/p**2:0);return {w:w.slice(0,3),cost,H};}
  function sample(w,t,kind="common",noise="quant",spread=1){const rows=[],pred=[.08,-.05,.03];for(let i=0;i<16;i++){const x=(40*(i%4-1.5)*spread+rnd()-.5)/f,y=(30*(Math.floor(i/4)-1.5)*spread+rnd()-.5)/f;let z=1;if(kind==="vary")z=.5+1.5*rnd();if(kind==="gradient")z=1/(1+1.1*y);const ref=rot([x*z,y*z,z],pred.map(v=>-v)),p=rot(ref,pred),q=rot(p,w).map((a,k)=>a+t[k]);let u=f*q[0]/q[2]+cx,v=f*q[1]/q[2]+cy;if(noise==="quant"){u=Math.round(u-.5)+.5;v=Math.round(v-.5)+.5;}else if(noise==="gaussian"){u+=sigma*normal();v+=sigma*normal();}if(kind==="outliers"&&i%5===0){u+=4;v-=3;}rows.push({j:[-f*x*y,f*(1+x*x),-f*y,f,0,-f*x],b:u-(f*x+cx)},{j:[-f*(1+y*y),f*x*y,f*x,0,f,-f*y],b:v-(f*y+cy)});}return rows;}
  const scenarios=["pure_rotation","common_translation","mixed_common","variable_depth","depth_gradient","outliers","coherent_scene_rotation","prior_mismatch","narrow_grid","gaussian_calibration"];
  const results=[];
  for(const name of scenarios){const sums=Array(5).fill(0),axis=[0,0,0];let accepted=0,badAccepted=0,acceptedN=0;const K=500;
    for(let k=0;k<K;k++){let w=Array.from({length:3},()=>prior*normal()),t=zero,kind="common",noise="quant",spread=1,apparent=w;
      if(["common_translation","mixed_common","variable_depth","depth_gradient"].includes(name))t=[(rnd()-.5)*.04,(rnd()-.5)*.04,0];
      if(["common_translation","variable_depth","depth_gradient","coherent_scene_rotation"].includes(name))w=zero;
      if(name==="variable_depth")kind="vary";
      if(name==="depth_gradient") {kind="gradient";t=[.02,0,0];}
      if(name==="outliers")kind="outliers";
      if(name==="prior_mismatch")w=[0,0,.6/D];
      if(name==="narrow_grid")spread=.25;
      if(name==="gaussian_calibration")noise="gaussian";
      apparent=name==="coherent_scene_rotation"?[0,0,.3/D]:w;
      const rows=sample(apparent,t,kind,noise,spread),a=fit(rows,3),b=fit(rows,6),m=fit(rows,6,prior),ok=m.cost<=threshold,g=ok?m.w:zero;
      const err=v=>norm(v.map((x,i)=>(x-w[i])*D));
      [zero,a.w,b.w,m.w,g].forEach((v,i)=>sums[i]+=err(v)**2);
      g.forEach((v,i)=>axis[i]+=((v-w[i])*D)**2);
      if(ok){accepted++;if(err(g)>.2)badAccepted++;acceptedN+=err(g)**2;}
    }
    results.push({name,K,rmse:sums.map(v=>Math.sqrt(v/K)),gated_axis_rmse:axis.map(v=>Math.sqrt(v/K)),accepted,badAccepted,accepted_rmse:accepted?Math.sqrt(acceptedN/accepted):null});
  }
  const row=sample(zero,zero,"common","none"),v=fit(row,6),m=fit(row,6,prior);
  const diag=H=>[0,1,2].map(i=>Math.sqrt(solve(H,Array.from({length:6},(_,j)=>+(i===j)))[i])*D);
  const sd={vision:diag(v.H),posterior:diag(m.H)};
  assert(sd.posterior.every((x,i)=>x<sd.vision[i]&&x<prior*D),"posterior covariance");
  const get=name=>results.find(r=>r.name===name);
  assert(get("common_translation").rmse[3]<get("common_translation").rmse[1],"common translation mitigation");
  assert(get("outliers").accepted===0,"gross outlier rejection in this fixture");
  assert(get("coherent_scene_rotation").badAccepted>0,"coherent motion counterexample");
  assert(get("prior_mismatch").rmse[4]>.2,"incorrect prior counterexample");
  assert(get("gaussian_calibration").accepted>=475&&get("gaussian_calibration").accepted<=500,"nominal gate calibration");
  return {seed:40001,prior_deg:prior*D,sigma,threshold,sd,results,checks};
}
console.log(JSON.stringify(experiment(),null,2));
