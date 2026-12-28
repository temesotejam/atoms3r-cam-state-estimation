'use strict';
// Synthetic deterministic quaternion extrapolation; no physical sensor data.
function experiment(){
 const k=Math.PI/180, norm=v=>Math.hypot(...v), scale=(v,s)=>v.map(x=>x*s), add=(a,b)=>a.map((x,i)=>x+b[i]);
 const mul=([w,x,y,z],[a,b,c,d])=>[w*a-x*b-y*c-z*d,w*b+x*a+y*d-z*c,w*c-x*d+y*a+z*b,w*d+x*c-y*b+z*a];
 const unit=v=>scale(v,1/norm(v));
 const exp=v=>{let n=norm(v);return n?[Math.cos(n/2),...scale(v,Math.sin(n/2)/n)]:[1,0,0,0]};
 const dist=(a,b)=>{const d=mul([a[0],-a[1],-a[2],-a[3]],b);return 2*Math.atan2(norm(d.slice(1)),Math.abs(d[0]))/k};
 const q0=exp([.4,-.7,.2]);
 let cases=0,checks=0,worse=0,maxRefDiff=0, maxApprox=0, maxExcess=0;
 const ck=x=>{checks++;if(!x)throw Error("check "+checks)};
 const rows=[];
 for(const age of [2.5,5,7.5,10,20]){
  let n=0,hold2=0,pred2=0,lin2=0,holdMax=0,predMax=0,linMax=0,accepted=0,acceptedMax=0;
  for(const rate of [0,100,500,1000])for(const accel of [0,1000,5000,20000])for(const bias of [0,2,20])for(const axis of [[1,0,0],[-1,0,0],[0,.6,.8]]){
   const h=age/1000,w=[rate*k,0,0],a=scale(axis,accel*k),b=[0,bias*k,0],wh=add(w,b);
   const reference=N=>{let q=q0;for(let i=0;i<N;i++){const wi=add(w,scale(a,h*(i+.5)/N));q=mul(q,exp(scale(wi,h/N)))}return unit(q)};
   const truth=reference(256),coarse=reference(128),v=scale(wh,h);
   const pred=mul(q0,exp(v)),lin=mul(q0,unit([1,...scale(v,.5)]));
   const e0=dist(q0,truth),e1=dist(pred,truth),e2=dist(lin,truth),approx=dist(pred,lin);
   const bound=bias*h+.5*accel*h*h,holdBound=rate*h+.5*accel*h*h;
   const approxBound=(norm(v)-2*Math.atan(norm(v)/2))/k;
   maxRefDiff=Math.max(maxRefDiff,dist(truth,coarse));maxApprox=Math.max(maxApprox,approx);
   maxExcess=Math.max(maxExcess,e1-bound);
   ck(e1<=bound+1e-6);ck(e0<=holdBound+1e-6);ck(e2<=bound+approxBound+1e-6);ck(Math.abs(approx-approxBound)<1e-8);
   if(e1>e0+1e-8)worse++;
   // Illustrative oracle gate uses assumed rate-error/acceleration bounds, not measured online.
   if(age<=10&&bound+approxBound<=.25){accepted++;acceptedMax=Math.max(acceptedMax,e2);ck(e2<=.25+1e-6)}
   n++;cases++;hold2+=e0*e0;pred2+=e1*e1;lin2+=e2*e2;
   holdMax=Math.max(holdMax,e0);predMax=Math.max(predMax,e1);linMax=Math.max(linMax,e2);
  }
  rows.push({age,n,holdRms:Math.sqrt(hold2/n),predRms:Math.sqrt(pred2/n),linRms:Math.sqrt(lin2/n),holdMax,predMax,linMax,accepted,acceptedMax});
 }
 // Negative control: sudden rate discontinuity violates assumed acceleration bound.
 const abruptTrue=mul(q0,exp([-.5*k*1000*.01,0,0]));
 const abruptPred=mul(q0,exp([.5*k*1000*.01,0,0]));
 const abruptError=dist(abruptTrue,abruptPred);ck(abruptError>9.999);
 // A stationary true body with false 20 deg/s rate is worse than simple hold.
 const staticError=dist(q0,mul(q0,exp([0,20*k*.01,0])));ck(Math.abs(staticError-.2)<1e-10);
 return {cases,checks,worse,maxRefDiff,maxApprox,maxExcess,abruptError,staticError,rows};
}
console.log(JSON.stringify(experiment(),null,2));
