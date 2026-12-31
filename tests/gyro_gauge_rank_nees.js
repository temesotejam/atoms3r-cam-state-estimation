// #259: rank-aware NEES in the eight-dimensional gauge quotient. Synthetic covariance tests only.
// Run: node tests/gyro_gauge_rank_nees.js
function run(){
 const n=8, N=4096, sd=[.03,.03,.03,.005,.005,.005,.04,.04], dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0), norm=a=>Math.hypot(...a);
 const I=()=>Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>+(i===j)));
 const U=Array.from({length:n},(_,i)=>Array.from({length:n},(_,j)=>Math.sqrt((j===0?1:2)/n)*Math.cos(Math.PI*(i+.5)*j/n)));
 const chi95=[null,3.841459,5.991465,7.814728,9.487729,11.070498,12.591587,14.067140,15.507313];
 function eig(P){
  let A=P.map(r=>r.slice()), V=I(), rotations=0;
  const scale=Math.max(...A.flat().map(Math.abs));
  for(let sweep=0;sweep<32;sweep++){
   let largest=0;
   for(let p=0;p<n;p++)for(let q=p+1;q<n;q++){
    const b=A[p][q];largest=Math.max(largest,Math.abs(b));if(Math.abs(b)<=scale*1e-15)continue;
    const theta=.5*Math.atan2(2*b,A[q][q]-A[p][p]), c=Math.cos(theta),s=Math.sin(theta),ap=A[p][p],aq=A[q][q];
    A[p][p]=c*c*ap-2*c*s*b+s*s*aq; A[q][q]=s*s*ap+2*c*s*b+c*c*aq;A[p][q]=A[q][p]=0;
    for(let k=0;k<n;k++){if(k!==p&&k!==q){let x=A[k][p],y=A[k][q];A[k][p]=A[p][k]=c*x-s*y;A[k][q]=A[q][k]=s*x+c*y;}let x=V[k][p],y=V[k][q];V[k][p]=c*x-s*y;V[k][q]=s*x+c*y;}
    rotations++;
   }
   if(largest<=scale*1e-14)return {v:V,l:A.map((r,i)=>r[i]),rotations};
  }
  throw Error("Jacobi nonconvergence");
 }
 // Covariance is in physical units; scale by fixed declared units, not by a possibly zero diagonal.
 function prepare(P,expected,fp32){
  if(P.flat().some(x=>!Number.isFinite(x)))throw Error("nonfinite covariance");
  const A=P.map((r,i)=>r.map((v,j)=>v/(sd[i]*sd[j])));
  const {v,l,rotations}=eig(A), tau=Math.max(...l.map(Math.abs))*(fp32?1e-6:1e-12);
  const active=l.map(x=>x>tau), rank=active.filter(Boolean).length;
  const status=l.some(x=>x < -tau)?"invalid_psd":rank!==expected?"rank_unresolved":"ok";
  return {v,l,active,rank,status,tau,rotations};
 }
 function evaluate(a,e){
  if(a.status!=="ok")return {status:a.status};
  const x=e.map((v,i)=>v/sd[i]);let nees=0, null2=0;
  for(let j=0;j<n;j++){let t=dot(a.v.map(r=>r[j]),x);if(a.active[j])nees+=t*t/a.l[j];else null2+=t*t;}
  const nullNorm=Math.sqrt(null2);
  // Illustrative tolerance in normalized coordinates; not a probabilistic threshold.
  return {status:nullNorm>1e-6*(1+norm(x))?"null_violation":a.rank===0?"no_stochastic_dof":"ok",nees,nullNorm};
 }
 function cov(V,l,F){return V.map((r,i)=>V.map((s,j)=>F(sd[i]*sd[j]*r.reduce((a,x,k)=>a+x*l[k]*s[k],0))));}
 const cases=[
  {name:"zero",l:Array(n).fill(0),rank:0,V:I()},
  {name:"clone",l:[0,0,0,1,.7,.5,.3,.2],rank:5,V:I()},
  {name:"dense5",l:[1,.8,.6,.4,.2,0,0,0],rank:5,V:U},
  {name:"full",l:[1,.8,.6,.4,.3,.2,.1,.05],rank:8,V:U},
  {name:"weak4",l:[1,.8,.6,.4,.3,.2,.1,1e-4],rank:8,V:U},
  {name:"weak8",l:[1,.8,.6,.4,.3,.2,.1,1e-8],rank:8,V:U},
  {name:"negative",l:[1,.8,.6,.4,.3,.2,.1,-1e-3],rank:7,V:U}
 ];
 const rows=[];let samples=0, nullChecks=0, maxRotations=0;
 for(const c of cases)for(const fp32 of [false,true]){
  const F=fp32?Math.fround:x=>x,P=cov(c.V,c.l,F),a=prepare(P,c.rank,fp32);
  maxRotations=Math.max(maxRotations,a.rotations);
  const desired=c.name==="negative"?"invalid_psd":c.name==="weak8"&&fp32?"rank_unresolved":"ok";
  if(a.status!==desired)throw Error(JSON.stringify({name:c.name,fp32,a,desired}));
  const row={name:c.name,fp32,rank:a.rank,status:a.status,mean:null,tail:null,maxOracleError:null};
  if(a.status==="ok"){
   let seed=0x12345678, sum=0,tail=0,err=0;
   const u=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296}, g=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
   for(let k=0;k<N;k++){
    const z=c.l.map(v=>v>0?g():0), e=c.V.map((r,i)=>sd[i]*r.reduce((s,v,j)=>s+v*Math.sqrt(c.l[j])*z[j],0)), b=evaluate(a,e);
    if(b.status!==(c.rank?"ok":"no_stochastic_dof"))throw Error(JSON.stringify({c:c.name,fp32,b}));
    sum+=b.nees;tail+=+(b.nees>chi95[c.rank]);err=Math.max(err,Math.abs(b.nees-dot(z,z)));samples++;
   }
   if(c.rank){row.mean=sum/N;row.tail=tail/N;row.maxOracleError=err;
    if(Math.abs(row.mean-c.rank)>.25||Math.abs(row.tail-.05)>.02||err>(fp32?.02:1e-5))throw Error(JSON.stringify(row));
   }
   if(c.rank<n){const j=c.l.indexOf(0),e=c.V.map((r,i)=>sd[i]*r[j]*.01),b=evaluate(a,e);
    if(b.status!=="null_violation"||Math.abs(b.nees)>1e-10)throw Error(JSON.stringify({c:c.name,fp32,b}));nullChecks++;
   }
  }
  rows.push(row);
 }
 return {rows,samples,nullChecks,maxRotations};
}
console.log(JSON.stringify(run(),null,2));
