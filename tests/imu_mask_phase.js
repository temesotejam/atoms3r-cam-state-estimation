// Synthetic event model, not BMI270 timing or measured data.
const assert = require('node:assert/strict');
function count(gyroPeriod, accelPeriod, phase, poll, duration=1000) {
  let g=0,a=0,paired=0,pg=false,pa=false;
  for(let t=0;t<duration;t++){
    if(t%gyroPeriod===0)pg=true;
    if(t%accelPeriod===phase)pa=true;
    if(t%poll===0){g+=Number(pg);a+=Number(pa);paired+=Number(pg&&pa);pg=pa=false;}
  }
  return {g,a,paired,dropped:a-paired};
}
const rows=Array.from({length:10},(_,p)=>count(5,10,p,1));
assert.deepEqual(rows.map(x=>x.paired),[100,0,0,0,0,100,0,0,0,0]);
assert(rows.every(x=>x.g===200&&x.a===100));
console.log(JSON.stringify(rows));
