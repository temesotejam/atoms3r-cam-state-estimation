// Synthetic discrete quaternion replay; no hardware or filter covariance validation.
// Run: node tests/clone_live_output_model.js
function run() {
  const mul=(a,b)=>[a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3],a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2],a[0]*b[2]-a[1]*b[3]+a[2]*b[0]+a[3]*b[1],a[0]*b[3]+a[1]*b[2]-a[2]*b[1]+a[3]*b[0]];
  const inv=q=>[q[0],-q[1],-q[2],-q[3]];
  const exp=v=>{const n=Math.hypot(...v),s=n?Math.sin(n/2)/n:0.5;return [Math.cos(n/2),...v.map(x=>x*s)]};
  const err=(a,b)=>{const q=mul(inv(a),b);return 2*Math.atan2(Math.hypot(...q.slice(1)),Math.abs(q[0]))*180/Math.PI};
  const assert=(b)=>{if(!b)throw Error("regression")};
  let seed=127; const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296};
  const vec=s=>Array.from({length:3},()=>s*(2*rand()-1));
  let cases=0,maxExact=0,maxWrongSide=0,rows=[];
  for(const hz of [200,400])for(const lag of [20,40,60,80]){
    const n=Math.ceil(hz*lag/1000), dt=1/hz;
    let sq=0,max=0;
    for(let trial=0;trial<300;trial++){
      const q0=exp(vec(2)), q1=mul(q0,exp(vec(.15))), b0=vec(.05), db=vec(.10), b1=b0.map((x,i)=>x+db[i]);
      const rates=Array.from({length:n},()=>vec(8));
      const replay=(q,b)=>rates.reduce((a,w)=>mul(a,exp(w.map((x,i)=>(x-b[i])*dt))),q);
      const old=replay(q0,b0), truth=replay(q1,b1), unchanged=replay(q1,b0);
      const transported=mul(mul(q1,inv(q0)),old);
      maxExact=Math.max(maxExact,err(transported,unchanged));
      maxWrongSide=Math.max(maxWrongSide,err(mul(old,mul(inv(q0),q1)),unchanged));
      const e=err(transported,truth);
      assert(e<=Math.hypot(...db)*n*dt*180/Math.PI+1e-9);
      sq+=e*e;max=Math.max(max,e);cases++;
    }
    rows.push({hz,lag,n,alignedFits:n<=15,rmse:+Math.sqrt(sq/300).toFixed(6),max:+max.toFixed(6)});
  }
  assert(maxExact<1e-9&&maxWrongSide>.1);
  // Coverage of a 16-sample history: integer grid, end at latest real sample.
  // An off-grid start uses ceil(lag/dt) intervals; a gap or epoch mismatch rejects.
  let coverageCases=0;
  for(const hz of [200,400])for(let lag=0;lag<=100000;lag+=125)
    for(const same of [false,true])for(const gap of [false,true]){
      const dt=1000000/hz,latest=200000,start=latest-lag,earliest=latest-15*dt;
      const ok=same&&start>=earliest&&(!gap||lag===0);
      const need=Math.ceil(lag/dt);
      assert(ok===(same&&need<=15&&(!gap||need===0)));coverageCases++;
    }
  return {cases,coverageCases,maxExact,maxWrongSide,rows};
}
console.log(JSON.stringify(run(),null,2));
