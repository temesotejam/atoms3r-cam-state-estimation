// 062: split residual-tail and innovation gates, synthetic exact-rank model.
// Run: node tests/visual_tail_gate_model.js
function run(){
  // Model in orthogonally transformed coordinates, fixed exact rank.
  // Unit Gaussian image noise, independent zero-mean Gaussian prior,
  // top innovation variances 5,2,1.25. No feature selection or actual image.
  const critical={1:[3.841459,5.023886],2:[5.991465,7.377759],3:[7.814728,9.348404],14:[23.684791,26.118948],15:[24.995790,27.488393],16:[26.296228,28.845351],17:[27.587112,30.191009],26:[38.885139,41.923170],27:[40.113272,43.194511],28:[41.337138,44.460792],29:[42.556968,45.722286]};
  let seed=62001,checks=0;const trials=10000;
  const uniform=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return (seed+.5)/4294967296;};
  const normal=()=>Math.sqrt(-2*Math.log(uniform()))*Math.cos(2*Math.PI*uniform());
  const check=(b,m)=>{if(!b)throw Error(m);++checks;};
  const rows=[];
  for(const m of [20,32])for(const r of [1,2,3]){
    const d=m-3-r;
    const acc=Array.from({length:3},()=>({innovation:0,tail:0,split:0,joint:0}));
    const vars=[5,2,1.25];
    for(let t=0;t<trials;t++){
      const z=Array.from({length:r},normal),tail=Array.from({length:d},normal);
      for(let mode=0;mode<3;mode++){
        let a=0,b=0;
        for(let j=0;j<r;j++){const v=Math.sqrt(vars[j])*z[j]+(mode===2&&j===0?8:0);a+=v*v/vars[j];}
        for(let j=0;j<d;j++){const v=tail[j]+(mode===1&&j<4?4:0);b+=v*v;}
        const o=acc[mode];
        o.innovation+=Number(a>critical[r][0]);
        o.tail+=Number(b>critical[d][0]);
        o.split+=Number(a>critical[r][1]||b>critical[d][1]);
        o.joint+=Number(a+b>critical[m-3][0]);
        check(Number.isFinite(a+b)&&a>=0&&b>=0,"valid scores");
      }
    }
    const rates=acc.map(o=>Object.fromEntries(Object.entries(o).map(([k,v])=>[k,v/trials])));
    for(const key of ["innovation","tail","split","joint"])check(Math.abs(rates[0][key]-.05)<.012,"nominal rejection");
    check(rates[1].split>rates[1].innovation+.7,"tail detects orthogonal anomaly");
    check(rates[2].split>rates[2].tail+.55,"innovation detects aligned anomaly");
    check(rates[1].innovation===rates[0].innovation&&rates[2].tail===rates[0].tail,"orthogonality");
    rows.push({m,r,d,nominal:rates[0],tailAnomaly:rates[1],alignedAnomaly:rates[2]});
  }
  return {trialsPerCondition:trials,conditions:18,evaluations:18*trials,checks,rows};
}
console.log(JSON.stringify(run(),null,2));
