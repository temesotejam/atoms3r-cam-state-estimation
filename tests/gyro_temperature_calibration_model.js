// Research 154: synthetic fixed-axis gyro thermal compensation; no device measurements.
// node tests/gyro_temperature_calibration_model.js
function run154(){
 const dt=.005,N=12000,ref=25,maxAge=.25;
 let checks=0;const ok=(x,m)=>{if(!x)throw Error(m);checks++};
 function decode(u){return !Number.isInteger(u)||u<0||u>65535||u===0x8000?null:23+(u>=32768?u-65536:u)/512}
 const encode=t=>(Math.round((t-23)*512)+65536)%65536;
 function rng(seed){let s=seed>>>0;return ()=>{let x=-6;for(let i=0;i<12;i++){s^=s<<13;s^=s>>>17;s^=s<<5;x+=((s>>>0)+.5)/4294967296}return x}}
 const norm=v=>Math.hypot(...v),mean=v=>v.reduce((a,b)=>a+b,0)/v.length;
 function fit(rows){const mt=mean(rows.map(x=>x.t)),v=rows.reduce((s,x)=>s+(x.t-mt)**2,0);return v<1e-9?null:[0,1,2].map(j=>rows.reduce((s,x)=>s+(x.t-mt)*x.g[j],0)/v)}
 function update(s,t,u){const temp=decode(u);if(!Number.isFinite(t)||temp===null||t<=s.t)return false;s.t=t;s.temp=temp;return true}
 const fresh=(s,t)=>Number.isFinite(s.t)&&t>=s.t&&t-s.t<=maxAge+1e-12;
 for(const [u,v] of [[0,23],[0x7fff,87-1/512],[0x8001,-41+1/512],[0xffff,23-1/512],[0x8000,null]])ok(decode(u)===v,"decode");
 const s={t:-Infinity,temp:null};
 ok(!fresh(s,0)&&!update(s,0,0x8000),"startup");
 ok(update(s,1,encode(25))&&fresh(s,1.25)&&!fresh(s,1.251),"fresh");
 ok(!update(s,1.1,0x8000)&&!update(s,.9,encode(30))&&s.temp===25&&s.t===1,"invalid or old");
 ok(update(s,2,encode(35))&&fresh(s,2),"recovery");
 ok(fit([{t:25,g:[0,0,0]},{t:25,g:[1,1,1]}])===null,"no excitation");
 const scenarios=[["nominal20",20,0,0,0,false],["extrap40",40,0,0,0,false],["cool20",-20,0,0,0,false],["nonlinear20",20,.0005,0,0,false],["changedSlope20",20,0,.5,0,false],["badCalibration20",20,0,0,.1,false],["dropout20",20,0,0,0,true]];
 const results={};let samples=0,trainSamples=0,bootSamples=0;
 for(const [label,rise,quad,change,contam,drop] of scenarios){
  const rows=[];
  for(let i=0;i<64;i++){
   const p=rng(41001+i),cal=rng(51001+i),boot=rng(61001+i),test=rng(71001+i);
   const b=[0,1,2].map(()=>.15*p()),k=[1,-.5,.75].map(v=>v*.02*(p()>0?1:-1));
   const plateaus=[25,35,45].map(t=>{const g=[0,0,0];for(let n=0;n<400;n++){for(let j=0;j<3;j++)g[j]+=(b[j]+k[j]*(t-ref)+(t===45&&j===0?contam:0)+.09*cal())/400;trainSamples++}return {t,g}});
   const kh=fit(plateaus),b0=[0,0,0];ok(kh!==null,"fit");
   for(let n=0;n<400;n++){for(let j=0;j<3;j++)b0[j]+=(b[j]+.09*boot())/400;bootSamples++}
   let a=[0,0,0],c=[0,0,0],ideal=[0,0,0],st={t:-Infinity,temp:null},stale=0,peak=0,hold=0;
   for(let n=0;n<N;n++){
    const t=n*dt,T=ref+rise*t/60;
    if(n%20===0)update(st,t,drop&&t>=20&&t<40?0x8000:encode(T));
    if(!fresh(st,t))stale++;
    const d=st.temp===null?0:st.temp-ref;
    for(let j=0;j<3;j++){const rate=b[j]+k[j]*(1+change)*(T-ref)+(j===0?quad*(T-ref)**2:0)+.09*test();a[j]+=(rate-b0[j])*dt;c[j]+=(rate-b0[j]-kh[j]*d)*dt;ideal[j]+=(rate-b0[j]-k[j]*(T-ref))*dt}
    peak=Math.max(peak,norm(c));hold=Math.max(hold,Math.abs(T-(st.temp??ref)));samples++;
   }
   ok(Number.isFinite(norm(c))&&stale===(drop?3969:0),"stale count="+stale);
   rows.push({raw:norm(a),corrected:norm(c),ideal:norm(ideal),peak,hold,stale:100*stale/N,kerr:norm(kh.map((x,j)=>x-k[j]))});
  }
  const rms=k=>Math.sqrt(mean(rows.map(x=>x[k]**2)));
  results[label]={raw:rms("raw"),corrected:rms("corrected"),ideal:rms("ideal"),peak:rms("peak"),maxHold:Math.max(...rows.map(x=>x.hold)),stale:mean(rows.map(x=>x.stale)),slopeRmse:rms("kerr")};
 }
 ok(results.nominal20.corrected<results.nominal20.raw&&results.nonlinear20.corrected>results.nominal20.corrected,"contrast");
 return {trials:64*scenarios.length,samples,trainSamples,bootSamples,checks,results};
}
console.log(JSON.stringify(run154(),null,2));
