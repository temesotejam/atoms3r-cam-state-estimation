"use strict";
// Synthetic scalar reference, angles in degrees. No hardware or image data.
function run() {
  let seed=57001, checks=0;
  const assert=(x)=>{if(!x)throw Error("check "+checks);++checks;};
  const near=(a,b)=>assert(Math.abs(a-b)<1e-10);
  function u(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296;}
  function normal(){return Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());}
  const p=4,q=.12**2,n=100000;
  const output=[];
  for(const sigma of [.074,.3435,1.2]){
    const r=sigma*sigma;
    // Scalar relative angle d=x1-x0; common yaw uncertainty p is shared.
    const k=q/(q+r), v=q*r/(q+r);
    const k2=q/(q+2*r), v2=q*r/(q+2*r);
    const ki=(p+q)/(2*p+q+r), vi=p+q-(p+q)**2/(2*p+q+r);
    // Posterior information subtraction recovers the visual likelihood.
    near(1/v-1/q,1/r);
    near(k/v,1/r);
    near(1/(1/q+1/v),v2);
    // Joint covariance with cross-covariance p: H=[-1,+1].
    near((p+q-p)/(q+r),k);
    near(p+q-q*q/(q+r),p+v);
    near(p-p,0);
    let e1=0,e2=0,ei=0;
    for(let i=0;i<n;i++){
      const d=Math.sqrt(q)*normal(), y=d+sigma*normal();
      e1+=(d-k*y)**2;e2+=(d-k2*y)**2;ei+=(d-ki*y)**2;
    }
    const theoretical2=(1-k2)**2*q+k2*k2*r;
    const theoreticalI=(1-ki)**2*q+ki*ki*r;
    const mse=[e1/n,e2/n,ei/n];
    [v,theoretical2,theoreticalI].forEach((a,i)=>assert(Math.abs(mse[i]/a-1)<.035));
    assert(theoretical2>=v);assert(v2<v);assert(vi<p);
    output.push({sigma,correctGain:k,doubleGain:k2,independentGain:ki,correctReported:Math.sqrt(v),doubleReported:Math.sqrt(v2),correctRMSE:Math.sqrt(mse[0]),doubleRMSE:Math.sqrt(mse[1]),independentRMSE:Math.sqrt(mse[2]),correctAbsoluteSD:Math.sqrt(p+v),independentReportedAbsoluteSD:Math.sqrt(vi),doubleConsistency:theoretical2/v2});
  }
  // Rank-zero axis: no likelihood, but recycling the posterior halves q.
  near(1/q-1/q,0);near(1/(1/q+1/q),q/2);
  // With an arbitrarily uncertain common yaw, relative information is unchanged.
  for(const common of [0,1,4,100]) near(common+q-common,q);
  return {checks,nPerCondition:n,output};
}
console.log(JSON.stringify(run(),null,2));
