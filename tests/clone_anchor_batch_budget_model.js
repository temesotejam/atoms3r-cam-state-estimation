// Research 150: stationary-window batch means and adaptive reset intercept.
// Synthetic JS double; node tests/clone_anchor_batch_budget_model.js
function run150(){
 const N=100,M=20,K=N/M,D=180/Math.PI,sigma=.015, c149=2.2825241;
 let windows=0,checks=0;
 function rng(seed){let s=seed>>>0; const u=()=>{s^=s<<13;s^=s>>>17;s^=s<<5;return ((s>>>0)+.5)/4294967296};return ()=>Math.sqrt(-2*Math.log(u()))*Math.cos(2*Math.PI*u());}
 function window(seed,rho,h=0,bias=0,normOne=false){
  const rand=rng(seed), noise=[sigma*rand(),sigma*rand(),sigma*rand()], sum=[0,0,0], block=[0,0,0], bsum=[0,0,0];let bss=0,ss=0;
  const signal=[h+bias,0,normOne?Math.sqrt(1-h*h):1];
  for(let i=0;i<N;i++){for(let j=0;j<3;j++){if(i)noise[j]=rho*noise[j]+sigma*Math.sqrt(1-rho*rho)*rand();const a=signal[j]+noise[j];sum[j]+=a;block[j]+=a;ss+=a*a;}
   if((i+1)%M===0){for(let j=0;j<3;j++){const v=block[j]/M;bsum[j]+=v;bss+=v*v;block[j]=0;}}
  }
  const mean=sum.map(x=>x/N), mag=Math.hypot(...mean), bmean=bsum.map(x=>x/K),sd=Math.sqrt(Math.max(0,ss/N-mag*mag));
  // Total 3-axis variance of the mean, using five non-overlapping block means.
  const se=Math.sqrt(Math.max(0,(bss-K*bmean.reduce((s,x)=>s+x*x,0))/(K*(K-1))))/mag*D;
  const error=Math.atan2(Math.hypot(mean[0],mean[1]),mean[2])*D;
  const scale=Math.max(.25*c149,se);
  if(!Number.isFinite(error+se+sd)||mean.some((x,i)=>Math.abs(x-bmean[i])>1e-12))throw Error("block arithmetic");
  checks++;windows++;
  return {error,se,scale,accepted:mag>=.9&&mag<=1.1&&sd<=.04};
 }
 function group(seed,n,rho,h=0,bias=0,normOne=false){return Array.from({length:n},(_,i)=>window((seed+Math.imul(i+1,0x9e3779b9))>>>0,rho,h,bias,normOne));}
 function factor(a){const x=a.filter(v=>v.accepted).map(v=>v.error/v.scale).sort((a,b)=>a-b); const rank=Math.ceil((x.length+1)*.95);if(rank>x.length)throw Error("too few accepted");return x[rank-1];}
 const training=[0,.5,.95].map((r,i)=>group(10001+i*1000000,512,r));
 const nominalFactor=Math.max(1,factor(training[0])), robustFactor=Math.max(1,...training.map(factor));
 function theory(r){const v=n=>(n+2*Array.from({length:n-1},(_,i)=>(n-i-1)*r**(i+1)).reduce((a,b)=>a+b,0))/(n*n);
  return {effectiveN:1/v(N),expectedVarianceRatio:(v(M)-v(N))/((K-1)*v(N))};}
 function stats(a){let acc=0,sq=0,ses=0;const names=["fixedSmall","fixedWide","adaptiveNominal","adaptiveMixed"], out=Object.fromEntries(names.map(n=>[n,{covered:0,sumBound:0,sumLifetime:0}]));
  for(const v of a){if(!v.accepted)continue;acc++;sq+=v.error**2;ses+=v.se;
   const bounds=[.25*c149,c149,nominalFactor*v.scale,robustFactor*v.scale];
   for(let j=0;j<names.length;j++){const b=bounds[j],o=out[names[j]];o.covered+=+(v.error<=b);o.sumBound+=b;o.sumLifetime+=Math.max(0,(8-b)/(c149*.33));}
  }
  for(const o of Object.values(out)){o.coverage=o.covered/acc;o.meanBound=o.sumBound/acc;o.meanLifetime=o.sumLifetime/acc;delete o.sumBound;delete o.sumLifetime;}
  return {accepted:acc,total:a.length,rmse:Math.sqrt(sq/acc),meanSE:ses/acc,...out};
 }
 const configs=[["white",0,0,0,false],["rho05",.5,0,0,false],["rho08",.8,0,0,false],["rho095",.95,0,0,false],["rho099",.99,0,0,false],["bias002g",.95,0,.02,false],["falseStatic",.95,.25,0,false],["normOne",.95,.25,0,true]];
 const groups={};configs.forEach(([name,r,h,b,z],i)=>groups[name]={...stats(group(200000000+i*1000000,1024,r,h,b,z)),theory:theory(r)});
 if(!(groups.white.fixedSmall.coverage>.95&&groups.rho095.fixedSmall.coverage<groups.rho095.fixedWide.coverage&&groups.falseStatic.adaptiveMixed.coverage<.1&&groups.normOne.adaptiveMixed.coverage<.1))throw Error("expected comparison");checks++;
 return {nominalFactor,robustFactor,trainingFactors:training.map(factor),groups,windows,samples:windows*N,checks};
}
console.log(JSON.stringify(run150(),null,2));
