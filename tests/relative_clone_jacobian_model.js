// 061: independent double-precision SO(3) finite differences and delayed scalar update.
// Run: node tests/relative_clone_jacobian_model.js
function run(){
const I=()=>[[1,0,0],[0,1,0],[0,0,1]];
const T=a=>a[0].map((_,j)=>a.map(r=>r[j]));
const M=(a,b)=>a.map(r=>T(b).map(c=>r.reduce((s,v,i)=>s+v*c[i],0)));
const add=(a,b)=>a.map((r,i)=>r.map((v,j)=>v+b[i][j]));
const scale=(a,s)=>a.map(r=>r.map(v=>v*s));
const hat=([x,y,z])=>[[0,-z,y],[z,0,-x],[-y,x,0]];
const exp=v=>{const n=Math.hypot(...v),k=hat(v);return add(add(I(),scale(k,n?Math.sin(n)/n:1)),scale(M(k,k),n?(1-Math.cos(n))/(n*n):.5));};
const vee=a=>[(a[2][1]-a[1][2])/2,(a[0][2]-a[2][0])/2,(a[1][0]-a[0][1])/2];
const D=(a,b,c)=>M(M(M(c,T(b)),a),T(c));
const mv=(a,v)=>M(a,v.map(x=>[x])).map(r=>r[0]);
const sub=(a,b)=>a.map((x,i)=>x-b[i]);
const maxabs=a=>Math.max(...a.flat(Infinity).map(Math.abs));
let seed=61001,checks=0,maxJac=0,maxGauge=0,maxRows=0;
const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
const vec=()=>Array.from({length:3},()=>2*rand()-1);
const ck=(v,m)=>{if(!v)throw Error(m);checks++;};
const eps=1e-6;
for(let n=0;n<1000;n++){
 const r0=exp(vec()),r1=exp(vec()),c=exp(vec()),d=D(r0,r1,c);
 const J0=M(d,c),J1=scale(c,-1);
 for(let k=0;k<6;k++){
  const v=[0,0,0];v[k%3]=eps;
  const plus=k<3?D(M(r0,exp(v)),r1,c):D(r0,M(r1,exp(v)),c);
  const minus=k<3?D(M(r0,exp(v.map(x=>-x))),r1,c):D(r0,M(r1,exp(v.map(x=>-x))),c);
  const numeric=vee(scale(add(M(plus,T(d)),scale(M(minus,T(d)),-1)),1/(2*eps)));
  const expected=T(k<3?J0:J1)[k%3];
  const err=maxabs(sub(numeric,expected));maxJac=Math.max(maxJac,err);ck(err<1e-8,"Jacobian");
 }
 const world=exp(vec());const gauge=maxabs(add(D(M(world,r0),M(world,r1),c),scale(d,-1)));maxGauge=Math.max(maxGauge,gauge);ck(gauge<1e-12,"finite gauge");
 const g=vec(),g0=mv(T(r0),g),g1=mv(T(r1),g);
 const cancel=add(mv(J0,g0).map(x=>[x]),mv(J1,g1).map(x=>[x]));
 ck(maxabs(cancel)<1e-12,"tangent gauge");
 for(let rank=1;rank<=3;rank++){
  const B=Array.from({length:rank},vec);
  const H=M(B,J1).map((r,i)=>[...r,0,0,0,...M(B,J0)[i]]);
  const state=[...g1,0,0,0,...g0];const err=maxabs(mv(H,state));maxRows=Math.max(maxRows,err);ck(err<1e-12,"compressed gauge");
 }
}
// scalar delayed relative measurement y=e1-e0+n, e2=e1+d12.
// Units deg^2 for clarity; current state covariance retains common global offset p.
const p=4,q=.12**2,r=.074**2;
const rows=[];
for(const sigma of [0,.06,.12,.24,.5]){
 const q2=sigma*sigma;
 const exact=q/(q+r),wrong=(q+q2)/(q+q2+r);
 const exactVar=p+q+q2-q*q/(q+r);
 const wrongReported=p+(q+q2)*r/(q+q2+r);
 const wrongActual=p+(1-wrong)**2*q+q2+wrong*wrong*r;
 ck(exactVar>=p+q2-1e-12,"unobserved future noise");
 ck(wrongActual>=exactVar-1e-12,"optimal gain");
 rows.push({sigma,exact,wrong,exactRelativeSD:Math.sqrt(exactVar-p),wrongActualRelativeSD:Math.sqrt(wrongActual-p),wrongReportedRelativeSD:Math.sqrt(wrongReported-p)});
}
return {checks,maxJac,maxGauge,maxRows,rows};
}
console.log(JSON.stringify(run(),null,2));
