// #258: gauge-invariant local NEES diagnostic; synthetic independent samples, not a filter or device test.
// Run: node tests/gyro_gauge_quotient_nees.js
function run(){
 const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0), scale=(a,s)=>a.map(x=>x*s), add=(a,b)=>a.map((x,i)=>x+b[i]), norm=a=>Math.hypot(...a), unit=a=>scale(a,1/norm(a)), cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const conj=q=>[q[0],-q[1],-q[2],-q[3]], mul=(a,b)=>[a[0]*b[0]-dot(a.slice(1),b.slice(1)),...add(add(scale(a.slice(1),b[0]),scale(b.slice(1),a[0])),cross(a.slice(1),b.slice(1)))];
 const exp=v=>{let t=norm(v);return [Math.cos(t/2),...scale(v,t?Math.sin(t/2)/t:.5)]};
 const log=q=>{q=unit(q);if(q[0]<0)q=scale(q,-1);let v=q.slice(1),s=norm(v);return scale(v,s?2*Math.atan2(s,q[0])/s:2)};
 const rot=(q,v)=>mul(mul(q,[0,...v]),conj(q)).slice(1);
 const tr=a=>a[0].map((_,i)=>a.map(r=>r[i])), mm=(a,b)=>{let bt=tr(b);return a.map(r=>bt.map(c=>dot(r,c)))};
 const maxdiff=(a,b)=>Math.max(...a.map((x,i)=>Math.abs(x-b[i])));
 function whiten(L,e){let z=[];for(let i=0;i<e.length;i++){let s=e[i];for(let j=0;j<i;j++)s-=L[i][j]*z[j];z[i]=s/L[i][i]}return dot(z,z)}
 const ez=[0,0,1], N=4096, rows=[];let maxError=0,maxGauge=0,maxProjection=0,largestNaive=0;
 for(const tilt of [.03,.15])for(const yawSigma of [0,.3,1,2]){
  let seed=0x12345678;const u=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296};const gauss=()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());
  const sd=[.02,.035,.05,.008,.014,.025,tilt,tilt*.35], L=sd.map((s,i)=>sd.map((_,j)=>i===j?s:j===i-1?.32*s:j===0&&i>1?-.18*s:0));
  const C=mm(L,tr(L));let sum=0,naive=0,tail=0,naiveTail=0,err=0;
  for(let k=0;k<N;k++){
   const z=Array.from({length:8},gauss), x=L.map(r=>dot(r,z)), yaw=gauss()*yawSigma;
   const qr=exp([.4*Math.sin(k*.17),.7*Math.cos(k*.13),.8*Math.sin(k*.07)]), m=exp([.3,-.2,.1]);
   const g=rot(qr,ez), t1=unit(cross(g,Math.abs(g[0])<.8?[1,0,0]:[0,1,0])),t2=cross(g,t1), t=add(scale(t1,x[6]),scale(t2,x[7]));
   const qt=mul(mul(exp(scale(t,-1)),qr),exp([0,0,yaw])), mt=mul(exp(scale(x.slice(0,3),-1)),m), qi=mul(mt,qt);
   const d=scale(log(mul(mul(qi,conj(qt)),conj(m))),-1), gt=rot(qt,ez), v=cross(gt,g), a=norm(v), tiltErr=scale(v,a?Math.atan2(a,dot(gt,g))/a:1);
   const e=[...d,...x.slice(3,6),dot(t1,tiltErr),dot(t2,tiltErr)];
   const bad=scale(log(mul(qt,conj(qr))),-1), en=[...d,...x.slice(3,6),dot(t1,bad),dot(t2,bad)];
   const ne=whiten(L,e), nn=whiten(L,en);sum+=ne;naive+=nn;tail+=+(ne>15.507313);naiveTail+=+(nn>15.507313);
   err=Math.max(err,maxdiff(e,x));maxError=Math.max(maxError,Math.abs(ne-dot(z,z)));
   // Same common world yaw applied to both attitudes: relative rotation and gravity unchanged.
   const yy=exp([0,0,2.3]), q2=mul(qt,yy), i2=mul(qi,yy);
   maxGauge=Math.max(maxGauge,maxdiff(rot(q2,ez),gt),norm(log(mul(mul(i2,conj(q2)),conj(mt)))));
   // Lift C into 9-state coordinates and add independent gauge variance.
   if(k%64===0){
    const B=Array.from({length:9},(_,i)=>Array.from({length:8},(_,j)=>i<6?+(i===j):j===6?t1[i-6]:j===7?t2[i-6]:0));
    const n=[0,0,0,0,0,0,...g], P=mm(mm(B,C),tr(B)).map((r,i)=>r.map((v,j)=>v+yawSigma*yawSigma*n[i]*n[j]));
    const recovered=mm(mm(tr(B),P),B);
    maxProjection=Math.max(maxProjection,maxdiff(recovered.flat(),C.flat()));
   }
  }
  rows.push({tilt,yawSigma,n:N,mean:sum/N,naiveMean:naive/N,tail:tail/N,naiveTail:naiveTail/N,maxCoordinateError:err});largestNaive=Math.max(largestNaive,naive/N);
 }
 if(maxError>1e-9||maxGauge>1e-12||maxProjection>1e-12||rows.some(r=>Math.abs(r.mean-8)>.25||Math.abs(r.tail-.05)>.02)||largestNaive<10)throw Error(JSON.stringify({rows,maxError,maxGauge,maxProjection}));
 return {rows,maxError,maxGauge,maxProjection,total:N*rows.length};
}
console.log(JSON.stringify(run(),null,2));
