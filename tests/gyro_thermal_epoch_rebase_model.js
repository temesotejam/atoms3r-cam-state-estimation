// Deterministic synthetic SO(3) calibration-boundary experiment; no hardware or existing C++ kernel.
function run(){
 const pi=Math.PI, rad=pi/180, deg=180/pi;
 const add=(a,b)=>a.map((x,i)=>x+b[i]), sub=(a,b)=>a.map((x,i)=>x-b[i]), scale=(a,k)=>a.map(x=>x*k), norm=a=>Math.hypot(...a);
 const mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
 const step=(q,w,dt)=>{const n=norm(w),h=n*dt/2,k=n?Math.sin(h)/n:dt/2;const p=mul(q,[Math.cos(h),...scale(w,k)]);return scale(p,1/norm(p));};
 const err=(a,b)=>{const d=mul([a[0],-a[1],-a[2],-a[3]],b);return 2*Math.atan2(norm(d.slice(1)),Math.abs(d[0]))*deg;};
 const init=[1,0,0,0], rates=[200,400,1000], ds=[.05,.2,.5,2];
 let checks=0;function check(c){checks++;if(!c)throw Error("failed check "+checks);}
 let rows=[];
 for(const hz of rates)for(const mag of ds){
  let n=0, ss=[0,0,0], max=[0,0,0];
  for(let seed=0;seed<16;seed++)for(let cut=1;cut<15;cut++){
   const t=1/hz;const u=[Math.cos(seed*.71),Math.sin(seed*.71),.35];const delta=scale(u,mag*rad/norm(u));
   const oldT=[.003,-.002,.001], oldR=[.001,.0004,-.0005], newT=add(oldT,delta),newR=sub(oldR,delta);
   check(norm(sub(add(oldT,oldR),add(newT,newR)))<1e-16);
   let truth=init,split=init,wrong=init,noRebase=init,anchor=init,post=init;
   for(let i=0;i<15;i++){
    const w=[2*Math.sin(seed+i*.17),1.1*Math.cos(i*.31-seed),.7*Math.sin(i*.21+.3*seed)];
    const measured=add(w,add(oldT,oldR)), stored=i<cut?oldT:newT;
    if(i===cut){anchor=truth;post=anchor;}
    truth=step(truth,w,t);
    split=step(split,sub(sub(measured,stored),i<cut?oldR:newR),t);
    wrong=step(wrong,sub(sub(measured,stored),newR),t);
    noRebase=step(noRebase,sub(sub(measured,stored),oldR),t);
    if(i>=cut)post=step(post,sub(sub(measured,newT),newR),t);
   }
   const e=[err(split,truth),err(wrong,truth),err(noRebase,truth)];
   check(e[0]<1e-10);check(err(post,truth)<1e-10);
   check(e[1]<=mag*cut*t+1e-10);check(e[2]<=mag*(15-cut)*t+1e-10);
   e.forEach((x,i)=>{ss[i]+=x*x;max[i]=Math.max(max[i],x);});n++;
  }
  rows.push({hz,mag,n,rmse:ss.map(x=>Math.sqrt(x/n)),max});
 }
 // Slope change after the boundary: deterministic fixed rebase is not a new physical calibration.
 const slopeCases=[];
 for(const dk of [.005,.01,.02])for(const dT of [5,20,40]){
  const T=60;let q=init;const hz=200;
  for(let i=0;i<T*hz;i++){const temp=dT*(i+.5)/(T*hz);q=step(q,[0,0,-dk*temp*rad],1/hz);}
  const expected=dk*dT*T/2;const actual=err(q,init);check(Math.abs(actual-expected)<1e-8);
  slopeCases.push({dk,dT,expected,actual});
 }
 return {rows,slopeCases,checks,cases:rows.reduce((a,r)=>a+r.n,0)};
}
console.log(JSON.stringify(run(),null,2));
