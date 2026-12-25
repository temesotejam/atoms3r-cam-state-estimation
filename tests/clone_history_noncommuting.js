"use strict";
// Independent double precision SO(3) model; no ESP32 timing claim.
function run(){
 const mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const exp=v=>{const a=Math.hypot(...v),s=a?Math.sin(a/2)/a:.5;return [Math.cos(a/2),...v.map(x=>s*x)];};
 const err=(a,b)=>{const d=mul([a[0],-a[1],-a[2],-a[3]],b);return 2*Math.atan2(Math.hypot(d[1],d[2],d[3]),Math.abs(d[0]))*180/Math.PI;};
 const mid=(q,a,b,T,l,h)=>mul(q,exp(a.map((x,i)=>(x+(b[i]-x)*(l+h)/2)*T*(h-l))));
 const integrate=(a,b,T,N)=>{let q=[1,0,0,0];for(let i=0;i<N;i++)q=mid(q,a,b,T,i/N,(i+1)/N);return q;};
 let checks=0;const rows=[];
 for(const ms of [5,10,20])for(const rate of [2,5,10,20]){
  let whole=0,split=0,conv=0;
  for(let k=1;k<=19;k++){
   const a=[rate,0,0],b=[0,rate,0],T=ms/1000,s=k/20,q=[1,0,0,0];
   const truth=integrate(a,b,T,1024),coarse=integrate(a,b,T,512);
   const single=mid(q,a,b,T,0,1),two=mid(mid(q,a,b,T,0,s),a,b,T,s,1);
   const e1=err(single,truth),e2=err(two,truth),ec=err(coarse,truth);
   if(!(e2<=e1+1e-10&&ec<e1/1000&&Number.isFinite(e2)))throw Error("noncommuting fixture");
   const c=[2*rate,0,0],col=integrate(a,c,T,1024);
   if(err(mid(mid(q,a,c,T,0,s),a,c,T,s,1),col)>1e-9)throw Error("collinear fixture");
   checks+=2;whole=Math.max(whole,e1);split=Math.max(split,e2);conv=Math.max(conv,ec);
  }
  rows.push({ms,rate,wholeDeg:whole,splitWorstDeg:split,referenceDeltaDeg:conv});
 }
 return {checks,rows};
}
if(typeof module!=="undefined"&&require.main===module)console.log(JSON.stringify(run(),null,2));
