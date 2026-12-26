// Research 145: synthetic tracked-point motion evidence; never a stationary proof.
// Run: node tests/clone_parallax_motion_evidence.js
function run145(){
 const f=145, n=500, th=.75, base=[.1,.3], rad=Math.PI/180;
 const cases=[
 ["stationary",0,0,0,1,0,0,0,0],["rotationOnly",0,0,0,1,10,0,0,0],
 ["slowSideNear",.02,0,0,1,10,0,0,0],["slowSideFar",.02,0,0,10,10,0,0,0],
 ["accelSideNear",0,0,2.45,1,10,0,0,0],["accelSideFar",0,0,2.45,10,10,0,0,0],
 ["forwardNear",0,.1,0,1,10,0,0,0],["forwardFar",0,.1,0,10,10,0,0,0],
 ["movingQuarter",0,0,0,1,0,4,.2,0],["movingMajority",0,0,0,1,0,12,.2,0],
 ["comovingAll",.1,0,0,1,0,16,.1,0],["trackLoss",0,0,0,1,0,0,0,6],
 ["rotationBias",0,0,0,1,10,0,0,0,2.5]
 ];
 function rng(seed){let x=seed>>>0;return ()=>{let s=-6;for(let i=0;i<12;i++){x^=x<<13;x^=x>>>17;x^=x<<5;s+=((x>>>0)+.5)/4294967296}return s}}
 function ry(p,a){const c=Math.cos(a),s=Math.sin(a);return [c*p[0]+s*p[2],p[1],-s*p[0]+c*p[2]]}
 function project(p){return [f*p[0]/p[2],f*p[1]/p[2]]}
 const dot=(a,b)=>a[0]*b[0]+a[1]*b[1];
 let checks=0;function check(v){if(!v)throw Error("check "+checks);checks++}
 const result={};
 for(const [name,vx,vz,ax,depth,yaw,moving,objectV,lost,drift=0.2] of cases){
  const counts=()=>({motion:0,low:0,unknown:0});const out={short:counts(),long:counts(),both:counts()};
  for(let seed=1;seed<=n;seed++){
   const random=rng(seed*8191);const angleNoise=[random(),random(),random()].map(x=>x*.08*rad);
   const frames=[[],[],[]], times=[0,...base];
   for(let i=0;i<16;i++){
    const x=[-60,-20,20,60][i%4],y=[-42,-14,14,42][Math.floor(i/4)], z=depth*(.8+.4*(i%5)/4);
    const p=[x*z/f,y*z/f,z];
    for(let j=0;j<3;j++){
     const t=times[j], camX=vx*t+.5*ax*t*t, objX=i<moving?objectV*t:0;
     const c=ry([p[0]+objX-camX,p[1],p[2]-vz*t],-yaw*t*rad);
     const pix=project(c).map(x=>x+.2*random());
     frames[j].push({pix,valid:i>=lost&&c[2]>0&&Math.abs(pix[0])<79&&Math.abs(pix[1])<59});
    }
   }
   function classify(j){
    let d=[],quadrants=[0,0,0,0];
    const a=-(yaw*times[j]+drift*times[j])*rad+angleNoise[j]-angleNoise[0];
    for(let i=0;i<16;i++){
     if(!frames[0][i].valid||!frames[j][i].valid)continue;
     const p=frames[0][i].pix,q=frames[j][i].pix,r=project(ry([p[0]/f,p[1]/f,1],a));
     const e=[q[0]-r[0],q[1]-r[1]];
     d.push(dot(e,e));quadrants[Number(p[0]>0)+2*Number(p[1]>0)]++;
    }
    if(d.length<12||quadrants.some(x=>x<2))return "unknown";
    d.sort((a,b)=>a-b);const mid=Math.floor(d.length/2),m=d.length%2?d[mid]:(d[mid-1]+d[mid])*.5;
    check(Number.isFinite(m)&&m>=0);
    return m>th*th?"motion":"low";
   }
   const a=classify(1),b=classify(2),c=a==="motion"||b==="motion"?"motion":a==="low"&&b==="low"?"low":"unknown";
   out.short[a]++;out.long[b]++;out.both[c]++;
   check(c!=="low"||a==="low"&&b==="low");
  }
  for(const v of Object.values(out))check(v.motion+v.low+v.unknown===n);
  result[name]=out;
 }
 check(result.accelSideNear.both.motion>result.accelSideNear.short.motion);
 check(result.slowSideFar.both.low>n*.9);
 check(result.comovingAll.both.low>n*.9);
 check(result.trackLoss.both.unknown===n);
 return {trials:n*cases.length,checks,thresholdPx:th,baselines:base,result};
}
console.log(JSON.stringify(run145(),null,2));
