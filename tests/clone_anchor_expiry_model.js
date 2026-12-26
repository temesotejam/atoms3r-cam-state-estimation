// Research 144: bounded-age scalar anchor counterexamples; not firmware.
// Run: node tests/clone_anchor_expiry_model.js
function run144(){
 const dt=.005,N=12000,seeds=8,deg=180/Math.PI, maxAge=20, threshold=10;
 const scenarios=["clean","ramp","rampOutage","falseRest","trueRest","camouflage"];
 const modes=["permanent","expireFallback","expireFreeze","periodicMain","externalReset"];
 const out={};let checks=0;
 const check=(v)=>{if(!v)throw Error("check "+checks);checks++};
 // One-axis model; gravity apparent tilt in degrees, no actual image tracker.
 function random(seed){let x=seed>>>0;return ()=>{x^=x<<13;x^=x>>>17;x^=x<<5;return 2*(x>>>0)/4294967296-1}}
 for(const scenario of scenarios)for(const mode of modes){
  let sum=0,stress=0,tail=0,accepted=0,expired=0,falseReject=0,badAccept=0,resets=0,poison=0;
  for(let s=1;s<=seeds;s++){
   const rand=random(s*8191), sign=s%2?1:-1, bias=sign*(.15+.02*s);
   let q=0,qa=0,age=0;
   for(let k=1;k<=N;k++){
    const t=k*dt, ramp=.25*Math.max(0,Math.min(1,(t-10)/10,(40-t)/10));
    const h=scenario==="clean"?0:scenario==="camouflage"?(t>=20&&t<40?.25:0):ramp;
    const apparent=scenario==="camouflage"?Math.asin(h)*deg:Math.atan(h)*deg;
    const n=scenario==="camouflage"?1:Math.hypot(1,h);
    const outage=scenario==="rampOutage"&&t>=10&&t<40;
    // Residual rate after nominal bias correction: deliberately larger during outage.
    const rate=bias+(outage?sign*.25:0)+.02*rand();
    const obs=apparent+.15*rand();
    q+=rate*dt;qa+=rate*dt;age+=dt;
    const declaration=(scenario==="falseRest"&&k===5000)||(scenario==="trueRest"&&k===8400);
    if(mode==="periodicMain"&&k%4000===0){qa=q;age=0;resets++;poison+=Number(Math.abs(qa)>5)}
    if(mode==="externalReset"&&declaration){qa=obs;age=0;resets++;poison+=Number(Math.abs(qa)>5)}
    const stale=age>=maxAge-1e-8, gate=Math.abs(obs-qa)<=threshold;
    let accept=n>=.9&&n<=1.1&&gate;
    if(stale&&mode==="expireFallback")accept=n>=.9&&n<=1.1;
    if(stale&&(mode==="expireFreeze"||mode==="externalReset"))accept=false;
    if(stale)expired++;
    if(accept){q+=1.5*dt*(obs-q);accepted++;badAccept+=Number(Math.abs(apparent)>5)}
    else falseReject+=Number(h===0);
    sum+=q*q;if(k>4000&&k<=6000)stress+=q*q;if(k>8000)tail+=q*q;
    if(k%200===0)check(Number.isFinite(q)&&Number.isFinite(qa)&&age>=0);
   }
  }
  out[scenario+"_"+mode]={rmse:Math.sqrt(sum/(N*seeds)),window:Math.sqrt(stress/(2000*seeds)),tail:Math.sqrt(tail/(4000*seeds)),accepted,expired,falseReject,badAccept,resets,poison};
 }
 // exact indistinguishable inertial/relative-rotation observations for static tilted vs accelerating level body.
 const a=14* Math.PI/180, tilted=[Math.sin(a),0,Math.cos(a)], level=[Math.sin(a),0,1+(Math.cos(a)-1)];
 check(Math.hypot(...tilted)-1<1e-12);check(tilted.every((x,i)=>Math.abs(x-level[i])<1e-12));
 check(out.falseRest_externalReset.poison===seeds);
 check(out.trueRest_externalReset.poison===0);
 check(out.ramp_expireFreeze.badAccept<out.ramp_expireFallback.badAccept);
 check(out.clean_expireFreeze.rmse>out.clean_expireFallback.rmse);
 return {checks,steps:N*seeds*scenarios.length*modes.length,assumedMaxAge:maxAge,out,ambiguity:{tiltDeg:14,linearAccelerationG:[Math.sin(a),0,Math.cos(a)-1],observed:tilted}};
}
console.log(JSON.stringify(run144(),null,2));
