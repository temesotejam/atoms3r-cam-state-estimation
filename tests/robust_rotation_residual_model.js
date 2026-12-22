"use strict";
// Host geometry model; no real images or device measurements.
function experiment(){
  const f=145,cx=79.5,cy=59.5,rad=180/Math.PI,threshold=1.1;
  const assert=(ok,msg)=>{if(!ok)throw new Error(msg)};
  const norm=a=>Math.hypot(...a);
  const dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0);
  const sub=(a,b)=>a.map((v,i)=>v-b[i]);
  function rotate(p,w){
    const t=norm(w); if(!t)return p.slice();
    const k=w.map(v=>v/t),c=Math.cos(t),s=Math.sin(t),d=dot(k,p);
    const cross=[k[1]*p[2]-k[2]*p[1],k[2]*p[0]-k[0]*p[2],k[0]*p[1]-k[1]*p[0]];
    return p.map((v,i)=>c*v+s*cross[i]+(1-c)*d*k[i]);
  }
  function sample(w,translation=[0,0,0],depth=i=>1,outlier=(i)=>[0,0],cluster=false,quantize=true){
    return Array.from({length:16},(_,i)=>{
      const u=cluster?70+i%4*4:19+40*(i%4),v=cluster?50+Math.floor(i/4)*4:14+30*Math.floor(i/4);
      const x=(u-cx)/f,y=(v-cy)/f,z=depth(i);
      const p=rotate([x*z,y*z,z],w).map((a,j)=>a+translation[j]);
      const d=outlier(i);
      let a=f*p[0]/p[2]+cx+d[0],b=f*p[1]/p[2]+cy+d[1];
      // Reference and measured positions both represent patch centers.
      if(quantize){a=Math.round(a-3.5)+3.5;b=Math.round(b-3.5)+3.5;}
      return {u,v,J:[[ -f*x*y,f*(1+x*x),-f*y],[-f*(1+y*y),f*x*y,f*x]],b:[a-u,b-v]};
    });
  }
  function fit(points,ids){
    const A=Array.from({length:3},()=>[0,0,0,0]);
    for(const i of ids)for(let r=0;r<2;r++){
      const j=points[i].J[r],b=points[i].b[r];
      for(let k=0;k<3;k++){for(let l=0;l<3;l++)A[k][l]+=j[k]*j[l];A[k][3]+=j[k]*b;}
    }
    for(let k=0;k<3;k++){
      let p=k;for(let i=k+1;i<3;i++)if(Math.abs(A[i][k])>Math.abs(A[p][k]))p=i;
      if(Math.abs(A[p][k])<1e-6)return null;
      [A[k],A[p]]=[A[p],A[k]];const d=A[k][k];
      for(let l=k;l<4;l++)A[k][l]/=d;
      for(let i=0;i<3;i++)if(i!==k){const m=A[i][k];for(let l=k;l<4;l++)A[i][l]-=m*A[k][l];}
    }
    return A.map(r=>r[3]);
  }
  function score(points,w){
    const ids=[];let sse=0;
    for(let i=0;i<points.length;i++){
      const p=points[i],du=dot(p.J[0],w)-p.b[0],dv=dot(p.J[1],w)-p.b[1],e=du*du+dv*dv;
      if(e<=threshold*threshold){ids.push(i);sse+=e;}
    }
    return {ids,sse};
  }
  function distributed(points,ids){
    if(ids.length<Math.max(8,Math.ceil(points.length*.6)))return false;
    const a=ids.map(i=>points[i].u),b=ids.map(i=>points[i].v);
    const quadrants=new Set(ids.map(i=>(points[i].u>=cx?1:0)+(points[i].v>=cy?2:0)));
    return Math.max(...a)-Math.min(...a)>=60&&Math.max(...b)-Math.min(...b)>=40&&quadrants.size>=3;
  }
  function consensus(points){
    let best=null,tries=0,scores=0;
    for(let i=0;i<points.length;i++)for(let j=i+1;j<points.length;j++){
      if(Math.hypot(points[i].u-points[j].u,points[i].v-points[j].v)<40)continue;
      tries++;const w=fit(points,[i,j]);if(!w||norm(w)>.04)continue;
      const s=score(points,w);scores+=points.length;
      if(!best||s.ids.length>best.ids.length||(s.ids.length===best.ids.length&&s.sse<best.sse))best=s;
    }
    if(!best||!distributed(points,best.ids))return {w:null,tries,scores,ids:best?.ids??[]};
    const w=fit(points,best.ids);if(!w||norm(w)>.04)return {w:null,tries,scores,ids:best.ids};
    const s=score(points,w);scores+=points.length;
    return {w:distributed(points,s.ids)?w:null,tries,scores,ids:s.ids};
  }
  const truth=[.006,-.008,.004],zero=[0,0,0];
  const cases=[
    ["pure_unrounded",truth,sample(truth,undefined,undefined,undefined,false,false)],
    ["pure_quantized",truth,sample(truth)],
    ["four_bad_matches",truth,sample(truth,undefined,undefined,i=>[0,5,10,15].includes(i)?[4,-3]:[0,0])],
    ["clustered",truth,sample(truth,undefined,undefined,undefined,true)],
    ["translation_10mm_Z1m",zero,sample(zero,[.01,0,0])],
    ["translation_10mm_Z0.5to2m",zero,sample(zero,[.01,0,0],i=>[.5,1,1.5,2][i%4])],
    ["majority_coherent_motion",zero,sample(zero,undefined,undefined,i=>i<12?[2,0]:[0,0])],
    ["no_rotation",zero,sample(zero,undefined,undefined,undefined,false,false)]
  ];
  const rows=cases.map(([name,w,p])=>{
    const ls=fit(p,p.map((_,i)=>i)),rob=consensus(p);
    return {name,ls_error_deg:ls?norm(sub(ls,w))*rad:null,rob_error_deg:rob.w?norm(sub(rob.w,w))*rad:null,accepted:!!rob.w,inliers:rob.ids.length,pair_fits:rob.tries,point_scores:rob.scores};
  });
  assert(rows[0].rob_error_deg<.02,"unrounded geometry");
  assert(rows[1].accepted&&rows[1].rob_error_deg<.3,"quantized geometry");
  assert(rows[2].accepted&&rows[2].rob_error_deg<rows[2].ls_error_deg,"outlier improvement");
  assert(!rows[3].accepted,"spatial degeneracy");
  assert(rows[4].accepted&&rows[4].rob_error_deg>.3,"translation counterexample");
  assert(rows[6].accepted&&rows[6].rob_error_deg>.3,"coherent motion counterexample");
  assert(rows[7].accepted&&rows[7].rob_error_deg<1e-9,"zero");
  assert(rows.every(r=>r.pair_fits<=120&&r.point_scores<=1936),"bounded cost");
  console.table(rows);
  return rows;
}
experiment();
