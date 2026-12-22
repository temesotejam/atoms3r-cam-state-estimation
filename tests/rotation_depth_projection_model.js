"use strict";
// Study 043: translation-aligned residual and inverse-depth gradient diagnostic.
// Derived from study 042, blob 3c5ed86a567819fa1c298db195265e6e0538c96f.
// Synthetic geometry only; no real image or target validation.
function experiment(){
  const f=145,cx=79.5,cy=59.5,D=180/Math.PI,sigma=1/Math.sqrt(12),prior=.12/D,zero=[0,0,0];
  // 99% chi-square quantiles for 2*n-3 degrees of freedom (n=8..16).
  const thresholds=[27.688,30.578,33.409,36.191,38.932,41.638,44.314,46.963,49.588];
  let seed=42001,checks=0;
  const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
  const normal=()=>Math.sqrt(-2*Math.log(Math.max(rnd(),1e-12)))*Math.cos(2*Math.PI*rnd());
  const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),norm=a=>Math.hypot(...a);
  const assert=(ok,msg)=>{if(!ok)throw Error(msg);checks++};
  function rot(p,w){const a=norm(w);if(!a)return p.slice();const k=w.map(v=>v/a),c=Math.cos(a),s=Math.sin(a),d=dot(p,k),q=[k[1]*p[2]-k[2]*p[1],k[2]*p[0]-k[0]*p[2],k[0]*p[1]-k[1]*p[0]];return p.map((v,i)=>c*v+s*q[i]+(1-c)*d*k[i]);}
  function solve(H,g){const n=6,M=H.map((r,i)=>[...r,g[i]]);for(let k=0;k<n;k++){let p=k;for(let i=k+1;i<n;i++)if(Math.abs(M[i][k])>Math.abs(M[p][k]))p=i;if(Math.abs(M[p][k])<1e-9)return null;[M[k],M[p]]=[M[p],M[k]];const d=M[k][k];for(let j=k;j<=n;j++)M[k][j]/=d;for(let i=0;i<n;i++)if(i!==k){const m=M[i][k];for(let j=k;j<=n;j++)M[i][j]-=m*M[k][j];}}return M.map(r=>r[n]);}
  function residual(p,w){return Math.hypot(p.b[0]-dot(w,p.j[0]),p.b[1]-dot(w,p.j[1]));}
  function fit(points,weights){const H=Array.from({length:6},()=>Array(6).fill(0)),g=Array(6).fill(0);
    points.forEach((p,k)=>{const weight=weights[k]/sigma**2;for(let a=0;a<2;a++)for(let i=0;i<6;i++){g[i]+=weight*p.j[a][i]*p.b[a];for(let j=0;j<6;j++)H[i][j]+=weight*p.j[a][i]*p.j[a][j];}});
    for(let i=0;i<3;i++)H[i][i]+=1/prior**2;
    return solve(H,g);
  }
  function spreadOK(points){if(points.length<10)return false;const xs=points.map(p=>p.x*f),ys=points.map(p=>p.y*f),q=new Set(points.map(p=>+(p.x>=0)+2*+(p.y>=0)));return Math.max(...xs)-Math.min(...xs)>=60&&Math.max(...ys)-Math.min(...ys)>=40&&q.size>=3;}
  // Centered, clipped vector residual correlation on adjacent grid cells.
  // Not a calibrated Moran test: selection, clipping and fitting affect the distribution.
  function spatialScore(points,w,selected){
    const rs=points.map(p=>{
      const r=p.b.map((v,a)=>v-dot(w,p.j[a]));
      const k=Math.min(1,1.5/Math.max(1e-12,norm(r)));
      return r.map(v=>v*k);
    });
    const mean=[0,1].map(a=>rs.reduce((s,r)=>s+r[a],0)/rs.length);
    const z=rs.map(r=>r.map((v,a)=>v-mean[a]));
    let num=0,den=0,edges=0;
    for(let i=0;i<points.length;i++)for(let j=i+1;j<points.length;j++){
      const a=points[i].cell,b=points[j].cell;
      if(Math.abs(a%4-b%4)+Math.abs((a>>2)-(b>>2))!==1)continue;
      num+=2*dot(z[i],z[j]);den+=dot(z[i],z[i])+dot(z[j],z[j]);edges++;
    }
    return {score:den>1e-12?num/den:0,edges,excluded:points.length-selected.length};
  }
  // Frozen 6D MAP estimate; fit two extra inverse-depth gradient coefficients
  // to clipped ALL-point residuals. Diagnostic only, not a corrected pose.
  function depthDiagnostic(points,w){
    const rows=points.map(p=>{
      const r=p.b.map((v,a)=>v-dot(w,p.j[a]));
      const k=Math.min(1,1.5/Math.max(1e-12,norm(r)));
      const v=p.j.map(j=>dot(j.slice(3),w.slice(3)));
      return {r:r.map(x=>x*k),v,x:p.x*f/60,y:p.y*f/45};
    });
    let E=0,A=0,V=0,h00=0,h01=0,h11=0,g0=0,g1=0;
    for(const {r,v,x,y} of rows){
      const vv=dot(v,v),rv=dot(r,v);
      E+=dot(r,r);V+=vv;
      if(vv>1e-12)A+=rv*rv/vv;
      h00+=vv*x*x;h01+=vv*x*y;h11+=vv*y*y;
      g0+=rv*x;g1+=rv*y;
    }
    const rms=Math.sqrt(V/points.length),det=h00*h11-h01*h01;
    const valid=rms>=.75&&h00>0&&h11>0&&det>1e-6*h00*h11&&E>1e-12;
    if(!valid)return {valid:false,rms,alignment:0,gain:0};
    const a=(h11*g0-h01*g1)/det,b=(h00*g1-h01*g0)/det;
    const alignment=A/E,gain=(a*g0+b*g1)/E;
    assert(alignment>=-1e-10&&alignment<=1+1e-10,"alignment bound");
    assert(gain>=-1e-10&&gain<=alignment+1e-10,"gradient projection bound");
    return {valid,rms,alignment,gain,a,b};
  }
  function estimate(points,robust){
    let weights=points.map(()=>1),w=fit(points,weights);
    const reject=(reason,n=0)=>({w:zero,ok:false,n,reason});
    if(!w)return reject("singular");
    if(robust){
      // Bounded point-level Huber IRLS. No early stopping or random search.
      for(let i=0;i<3;i++){weights=points.map(p=>Math.min(1,.8/Math.max(1e-12,residual(p,w))));w=fit(points,weights);if(!w)return reject("singular");}
    }
    const selected=robust?points.filter(p=>residual(p,w)<=1.1):points;
    if(!spreadOK(selected)||selected.length<.6*points.length)return reject("spread",selected.length);
    if(robust){w=fit(selected,selected.map(()=>1));if(!w)return reject("singular");}
    // No second selection: do not repeatedly remove inconsistent points until gate passes.
    const cost=selected.reduce((s,p)=>s+residual(p,w)**2/sigma**2,0)+dot(w.slice(0,3),w.slice(0,3))/prior**2;
    if(cost>thresholds[selected.length-8])return reject("gate",selected.length);
    return {w:w.slice(0,3),ok:true,n:selected.length,reason:"ok",bad:selected.filter(p=>p.bad).length,diag:spatialScore(points,w,selected),depth:depthDiagnostic(points,w)};
  }
  function sample(w,t,kind="common",noise="quant",nBad=0,spread=1,badKind="same"){
    const order=Array.from({length:16},(_,i)=>i);
    for(let i=15;i>0;i--){const j=Math.floor(rnd()*(i+1));[order[i],order[j]]=[order[j],order[i]];}
    const bad=new Set((badKind==="cluster"||badKind==="parallel")?[0,1,4,5]:order.slice(0,nBad)),pred=[.08,-.05,.03],points=[];
    for(let i=0;i<16;i++){
      const x=(40*(i%4-1.5)*spread+rnd()-.5)/f,y=(30*(Math.floor(i/4)-1.5)*spread+rnd()-.5)/f;
      const z=kind==="vary"?.5+1.5*rnd():kind==="gradient"?1/(1+1.1*y):kind==="step"?(i%4<2?.7:1.5):1;
      const ref=rot([x*z,y*z,z],pred.map(v=>-v)),p=rot(ref,pred),q=rot(p,w).map((a,k)=>a+t[k]);
      let u=f*q[0]/q[2]+cx,v=f*q[1]/q[2]+cy;
      if(noise==="quant"){u=Math.round(u-.5)+.5;v=Math.round(v-.5)+.5;}else{u+=sigma*normal();v+=sigma*normal();}
      if(bad.has(i)){if(badKind==="independent"){const a=rnd()*2*Math.PI;u+=5*Math.cos(a);v+=5*Math.sin(a);}else if(badKind==="parallel"){u+=5;}else{u+=4;v-=3;}}
      points.push({cell:i,x,y,b:[u-(f*x+cx),v-(f*y+cy)],j:[[-f*x*y,f*(1+x*x),-f*y,f,0,-f*x],[-f*(1+y*y),f*x*y,f*x,0,f,-f*y]],bad:bad.has(i)});
    }return points;
  }
  const scenarios=["pure_rotation","mixed_common","mixed_vary","mixed_gradient","outliers_4","mixed_common_outliers_4","mixed_vary_outliers_4","outliers_8","coherent_scene_rotation","prior_mismatch","narrow","gaussian","outliers_4_cluster","outliers_4_independent","mixed_step","mixed_parallel_cluster","mixed_forward_gradient"];
  const results=[],K=500;
  for(const name of scenarios){
    const sums=Array(7).fill(0),accepted=Array(6).fill(0),badAccepted=Array(6).fill(0),badPoints=Array(6).fill(0),selected=Array(6).fill(0),reasons={};let validDepth=0;
    for(let k=0;k<K;k++){
      let w=Array.from({length:3},()=>prior*normal()),t=zero,kind="common",noise="quant",nBad=0,spread=1;
      if(name.startsWith("mixed"))t=[(rnd()-.5)*.04,(rnd()-.5)*.04,0];
      if(name.includes("vary"))kind="vary";
      if(name.includes("gradient")){kind="gradient";t=[.02,0,0];}
      if(name==="mixed_step"){kind="step";t=[.02,0,0];}
      if(name==="mixed_parallel_cluster"){t=[.02,0,0];nBad=4;}
      if(name==="mixed_forward_gradient"){kind="gradient";t=[0,0,.02];}
      if(name.includes("outliers_4"))nBad=4;
      if(name.includes("outliers_8"))nBad=8;
      if(name==="coherent_scene_rotation")w=zero;
      if(name==="prior_mismatch")w=[0,0,.6/D];
      if(name==="narrow")spread=.25;
      if(name==="gaussian")noise="gaussian";
      const apparent=name==="coherent_scene_rotation"?[0,0,.3/D]:w;
      const badKind=name==="mixed_parallel_cluster"?"parallel":name.includes("cluster")?"cluster":name.includes("independent")?"independent":"same";
      const points=sample(apparent,t,kind,noise,nBad,spread,badKind),a=estimate(points,false),b=estimate(points,true);
      const gate=h=>b.ok&&b.diag.excluded>0&&b.diag.edges>=8&&b.diag.score>h?{...b,w:zero,ok:false,reason:"spatial"}:b;
      const c=gate(.2),d=gate(.4);
      if(b.ok&&b.depth.valid)validDepth++;
      const depthGate=(alignment,gain)=>b.ok&&b.diag.excluded>0&&b.depth.valid&&b.depth.alignment>alignment&&b.depth.gain>gain?{...b,w:zero,ok:false,reason:"depth"}:b;
      const e=depthGate(.65,.18),h=depthGate(.80,.30);
      if(b.ok){assert(b.diag.score>=-1-1e-12&&b.diag.score<=1+1e-12,"bounded score");assert(b.diag.edges===24,"grid edges");}
      const err=v=>norm(v.map((x,i)=>(x-w[i])*D));
      [zero,a.w,b.w,c.w,d.w,e.w,h.w].forEach((v,i)=>sums[i]+=err(v)**2);
      [a,b,c,d,e,h].forEach((r,i)=>{if(r.ok){accepted[i]++;selected[i]+=r.n;badPoints[i]+=r.bad;if(err(r.w)>.2)badAccepted[i]++;}});
      reasons[b.reason]=(reasons[b.reason]||0)+1;
    }
    results.push({name,K,validDepth,rmse:sums.map(v=>Math.sqrt(v/K)),accepted,badAccepted,badPoints,meanSelected:selected.map((v,i)=>accepted[i]?v/accepted[i]:null),reasons});
  }
  const get=n=>results.find(r=>r.name===n);
  assert(get("pure_rotation").accepted[1]>450,"clean rotation retention");
  assert(get("outliers_4").accepted[1]>get("outliers_4").accepted[0],"outlier recovery");
  assert(get("outliers_4").rmse[2]<get("outliers_4").rmse[0],"outlier improvement over IMU");
  assert(get("coherent_scene_rotation").badAccepted[1]>0,"coherent motion counterexample");
  assert(get("narrow").accepted[1]===0,"narrow geometry rejected");
  assert(get("gaussian").accepted[0]>=475,"baseline nominal calibration");
  assert(get("pure_rotation").accepted[2]===get("pure_rotation").accepted[1],"clean acceptance unchanged");
  assert(results.every(r=>r.accepted[2]<=r.accepted[3]&&r.accepted[3]<=r.accepted[1]),"nested gates");
  assert(results.every(r=>r.accepted[4]<=r.accepted[5]&&r.accepted[5]<=r.accepted[1]),"nested depth gates");
  return {seed:42001,checks,results};
}
// Node: node tests/rotation_depth_projection_model.js
console.log(JSON.stringify(experiment(),null,2));
