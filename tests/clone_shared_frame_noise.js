// 082: independent scalar Monte Carlo, shared-frame temporal measurement noise.
function experiment(){
  // Scalar conditional relative-rotation model: y_k=dt*b+e_k-e_(k-1)+w_k.
  const dt=.1, prior=.04**2, v=.02**2, r=.003**2, marginal=2*v+r, n=600, trials=512, times=[10,100,600];
  let checks=0; const check=(x,m)=>{checks++;if(!x)throw Error(m);};
  function rng(seed){let s=seed>>>0;const u=()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return ((s>>>0)+.5)/4294967296;};return ()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());}
  // Exact batch covariance for matched shared-frame model: tridiagonal diag=marginal, off=-v.
  function solve(y){const c=[],d=[];let den=marginal;c[0]=-v/den;d[0]=y[0]/den;for(let i=1;i<y.length;i++){den=marginal+v*c[i-1];c[i]=-v/den;d[i]=(y[i]+v*d[i-1])/den;}for(let i=y.length-2;i>=0;i--)d[i]-=c[i]*d[i+1];return d;}
  const q=solve(Array(n).fill(dt)), bp=1/(1/prior+dt*q.reduce((a,b)=>a+b,0));
  const results={};let maxBatchMeanDiff=0,maxBatchVarianceDiff=0;
  for(const fraction of [1,.5,0]){
    const agg=Array.from({length:2},()=>times.map(()=>({nees:0,nis:0,sq:0,var:0,lag:0,prevSq:0,curSq:0})));
    let rawLag=0,rawPrev=0,rawCur=0;
    for(let s=0;s<trials;s++){
      const norm=rng((0x82c00e11+Math.imul(s+1,0x9e3779b9))>>>0), truth=Math.sqrt(prior)*norm();
      let e0=Math.sqrt(v*fraction)*norm(), prevNoise=null;const y=[];
      // independent per-pair noise adjusted to keep exactly the same marginal variance.
      for(let k=0;k<n;k++){const e1=Math.sqrt(v*fraction)*norm(), w=Math.sqrt(r+2*v*(1-fraction))*norm(), noise=e1-e0+w;y.push(dt*truth+noise);if(prevNoise!==null){rawLag+=prevNoise*noise;rawPrev+=prevNoise**2;rawCur+=noise**2;}prevNoise=noise;e0=e1;}
      for(let mode=0;mode<2;mode++){
        let b=0,p=prior,e=0,u=v,c=0,prevInnov=null,idx=0;
        for(let k=0;k<n;k++){
          const z=y[k]-dt*b+(mode?e:0);
          // Augment fresh e_k with variance v; keep [b,e_k] after update.
          const a=dt*p-(mode?c:0), S=mode?dt*dt*p-2*dt*c+u+v+r:dt*dt*p+marginal;
          check(S>0 && Number.isFinite(S),"innovation variance");
          const iv=z/Math.sqrt(S);
          b+=a/S*z;p-=a*a/S;
          if(mode){e=v/S*z;u=v-v*v/S;c=-a*v/S;}
          check(p>0&&(!mode||(u>0&&p*u-c*c>0)),"positive posterior");
          if(k+1===times[idx]){
            const o=agg[mode][idx++],err=b-truth;o.nees+=err*err/p;o.nis+=iv*iv;o.sq+=err*err;o.var+=p;
            if(prevInnov!==null){o.lag+=prevInnov*iv;o.prevSq+=prevInnov**2;o.curSq+=iv**2;}
          }
          prevInnov=iv;
        }
        if(mode&&fraction===1){
          const bm=bp*q.reduce((sum,x,i)=>sum+x*y[i],0);
          maxBatchMeanDiff=Math.max(maxBatchMeanDiff,Math.abs(b-bm));maxBatchVarianceDiff=Math.max(maxBatchVarianceDiff,Math.abs(p-bp));
          check(Math.abs(b-bm)<1e-11&&Math.abs(p-bp)<1e-13,"batch equivalence");
        }
      }
    }
    const summarize=a=>a.map((o,i)=>({sec:times[i]*dt,nees:o.nees/trials,nis:o.nis/trials,biasRMSEDegS:Math.sqrt(o.sq/trials)*180/Math.PI,reportedSDDegS:Math.sqrt(o.var/trials)*180/Math.PI,innovationLag1:o.lag/Math.sqrt(o.prevSq*o.curSq)}));
    results[fraction]={rawLag1:rawLag/Math.sqrt(rawPrev*rawCur),theoryLag1:-v*fraction/marginal,independent:summarize(agg[0]),augmented:summarize(agg[1])};
  }
  return {checks,trials,steps:n,dt,maxBatchMeanDiff,maxBatchVarianceDiff,results};
}
console.log(JSON.stringify(experiment(),null,2));
