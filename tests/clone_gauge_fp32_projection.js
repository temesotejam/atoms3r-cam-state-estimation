// Standalone synthetic FP32 emulation, not firmware. Run: node tests/clone_gauge_fp32_projection.js
function test(){
 const f=Math.fround, add=(a,b)=>f(a+b), mul=(a,b)=>f(a*b), sub=(a,b)=>f(a-b), div=(a,b)=>f(a/b);
 const dot=(a,b)=>a.reduce((s,x,i)=>add(s,mul(x,b[i])),0);
 const norm=a=>Math.hypot(...a.flat()), T=a=>a[0].map((_,i)=>a.map(r=>r[i]));
 const md=(a,b)=>a.map(r=>T(b).map(c=>r.reduce((s,x,i)=>s+x*c[i],0)));
 const delta=(a,b)=>a.map((r,i)=>r.map((x,j)=>x-b[i][j]));
 let state=0xa017c032;const rnd=()=>{state^=state<<13;state^=state>>>17;state^=state<<5;return (state>>>0)/4294967296*2-1;};
 const mat=(m,n)=>Array.from({length:m},()=>Array.from({length:n},rnd));
 function basis(a,fp,threshold){
  const d=fp?dot:(x,y)=>x.reduce((s,v,i)=>s+v*y[i],0), m=fp?mul:(a,b)=>a*b,s=fp?sub:(a,b)=>a-b, v=fp?div:(a,b)=>a/b;
  const scale=Math.max(...a.flat().map(Math.abs));
  if(!Number.isFinite(scale)||scale===0)return null;
  const q=[];let min=Infinity,max=0;
  for(let c of T(a)){
   c=c.map(x=>v(x,scale));
   for(let pass=0;pass<2;pass++)for(const u of q){const k=d(u,c);c=c.map((x,i)=>s(x,m(k,u[i])));}
   const l=fp?f(Math.sqrt(d(c,c))):Math.sqrt(d(c,c)); min=Math.min(min,l);max=Math.max(max,l);
   if(!Number.isFinite(l)||l<=threshold*max)return null;
   q.push(c.map(x=>v(x,l)));
  }
  return q;
 }
 function apply(h,q,fp){
  const d=fp?dot:(x,y)=>x.reduce((s,v,i)=>s+v*y[i],0),m=fp?mul:(a,b)=>a*b,s=fp?sub:(a,b)=>a-b;
  return h.map(row=>{let r=row.slice();for(const u of q){let k=d(u,r);r=r.map((x,i)=>s(x,m(k,u[i])));}return r;});
 }
 function gram(h,a){
  const scale=Math.max(...a.flat().map(Math.abs)); if(!Number.isFinite(scale)||scale===0)return null;
  const c=T(a.map(r=>r.map(x=>div(x,scale)))),l=Array.from({length:3},()=>[0,0,0]);
  for(let i=0;i<3;i++)for(let j=0;j<=i;j++){let x=dot(c[i],c[j]);for(let k=0;k<j;k++)x=sub(x,mul(l[i][k],l[j][k]));if(i===j){if(!(x>0))return null;l[i][j]=f(Math.sqrt(x));}else l[i][j]=div(x,l[j][j]);}
  return h.map(r=>{let y=c.map(u=>dot(r,u)),z=[0,0,0];for(let i=0;i<3;i++){for(let j=0;j<i;j++)y[i]=sub(y[i],mul(l[i][j],y[j]));y[i]=div(y[i],l[i][i]);}for(let i=2;i>=0;i--){let t=y[i];for(let j=i+1;j<3;j++)t=sub(t,mul(l[j][i],z[j]));z[i]=div(t,l[i][i]);}return r.map((x,i)=>sub(x,dot(z,c.map(u=>u[i]))));});
 }
 const metrics=()=>({accepted:0,rejected:0,maxResidual:0,maxError:0});
 function record(m,h,a,out,ref){if(!out||!out.flat().every(Number.isFinite)){m.rejected++;return;}m.accepted++;m.maxResidual=Math.max(m.maxResidual,norm(md(out,a))/(norm(h)*norm(a)));m.maxError=Math.max(m.maxError,norm(delta(out,ref))/norm(h));}
 const results={};let checks=0;
 for(const e of [1,.1,.01,.001,.0001,.00001,0]){
  const qr=metrics(),g=metrics();
  for(let t=0;t<300;t++){
   let u=T(basis(mat(6,3),false,1e-12)),v=md(u,[[1,1,1],[0,e,0],[0,0,e]]);
   // scale invariance; case e=0 has exactly duplicate columns.
   const scale=[1e-12,1,1e12][t%3];const a=v.map(r=>r.map(x=>f(x*scale))),h=mat(3,6).map(r=>r.map(f));
   const ref=apply(h,T(u),false),q=basis(a,true,1e-4),out=q?apply(h,q,true):null;
   record(qr,h,a,out,ref);record(g,h,a,gram(h,a),ref);
   if(e>=.001&&(!out||norm(md(out,a))/(norm(h)*norm(a))>2e-6))throw Error("QR healthy");
   if(e<=.00001&&out)throw Error("QR reject");
   checks++;
  }
  results[String(e)]={qr,gram:g};
 }
 // Gauge-like blocks: two independent orthonormal 3x3 matrices with bounded perturbations.
 const qr=metrics(),g=metrics();
 for(let t=0;t<600;t++){
  const a=T(basis(mat(3,3),false,1e-12)).concat(T(basis(mat(3,3),false,1e-12))).map(r=>r.map(x=>f(x+.003*rnd())));
  const h=mat(3,6).map(r=>r.map(f)),ref=apply(h,basis(a,false,1e-12),false),q=basis(a,true,1e-4),out=q?apply(h,q,true):null;
  record(qr,h,a,out,ref);record(g,h,a,gram(h,a),ref);
  if(!out||norm(delta(out,ref))/norm(h)>2e-6)throw Error("gauge-like");checks++;
 }
 results.gaugeLike={qr,gram:g};
 for(const a of [Array.from({length:6},()=>[0,0,0]),[[NaN,1,2],...[1,2,3,4,5].map(()=>[1,2,3])],[[Infinity,1,2],...[1,2,3,4,5].map(()=>[1,2,3])]]){if(basis(a,true,1e-4))throw Error("invalid");checks++;}
 return {seed:"0xa017c032",checks,results};
}
console.log(JSON.stringify(test(), null, 2));
