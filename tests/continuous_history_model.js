// Timing-only host reference. No hardware, quaternion math, or actual concurrency.
class ContinuousHistory {
  // Timing-only reference model; q is intentionally omitted. Single owner.
  constructor(n=128,stateGap=10000,gyroGap=10000,gyroAge=10000) {
    if(!Number.isSafeInteger(n)||n<2||![stateGap,gyroGap,gyroAge].every(x=>Number.isSafeInteger(x)&&x>0))throw Error("config");
    this.n=n;this.sg=stateGap;this.gg=gyroGap;this.ga=gyroAge;
    this.slots=Array(n);this.next=0;this.count=0;this.epoch=0;
    this.last=null;
  }
  invalidate() {
    // Preserve the high-water time unless caller explicitly resets the clock.
    if(this.count){this.count=0;this.next=0;++this.epoch;}
  }
  resetClock(){this.invalidate();this.last=null;}
  at(i){return this.slots[(this.next+this.n-this.count+i)%this.n];}
  push(t,g,valid=true) {
    // t: actual state time; g: most recent accepted real gyro time.
    if(!Number.isSafeInteger(t)||!Number.isSafeInteger(g)||t<0||g<0||g>t)return "invalid_input";
    const prev=this.last;
    if(prev&&(t<=prev.t||g<prev.g))return "out_of_order";
    this.last={t,g};
    if(!valid||t-g>this.ga){this.invalidate();return "unusable";}
    if(this.count&&prev&&(t-prev.t>this.sg||g-prev.g>this.gg))this.invalidate();
    if(!this.count&&g!==t)return "wait_real_gyro";
    if(!this.count)++this.epoch;
    this.slots[this.next]={t,g};this.next=(this.next+1)%this.n;
    this.count=Math.min(this.n,this.count+1);
    return "stored";
  }
  bracket(t) {
    if(!this.count||t<this.at(0).t||t>this.at(this.count-1).t)return null;
    let lo=0,hi=this.count-1;
    while(lo<hi){const mid=lo+Math.floor((hi-lo)/2);if(this.at(mid).t<t)lo=mid+1;else hi=mid;}
    const b=this.at(lo),a=b.t===t?b:this.at(lo-1);
    // Return value copies, not views into the ring.
    return [{...a},{...b}];
  }
  pair(t0,t1,referenceEpoch) {
    if(!Number.isSafeInteger(t0)||!Number.isSafeInteger(t1)||t0>=t1||referenceEpoch!==this.epoch)return null;
    const a=this.bracket(t0),b=this.bracket(t1);
    return a&&b?{epoch:this.epoch,a,b}:null;
  }
}
function run(){
  function check(x,msg){if(!x)throw Error(msg);}
  const h=new ContinuousHistory(128);
  check(h.push(0,0)==="stored","first");
  const old=h.epoch;
  check(h.push(5000,0)==="stored","virtual state");
  check(h.push(10000,0)==="stored","age equality");
  check(h.pair(0,10000,old),"before dropout is known");
  // State gaps are only 5 ms, but a real-gyro gap of 15 ms must split.
  check(h.push(15000,15000)==="stored","new real gyro");
  check(!h.pair(0,15000,old)&&!h.pair(0,15000,h.epoch),"hidden gyro dropout");
  check(h.push(20000,15000)==="stored","virtual");
  const epoch=h.epoch, snapshot=h.pair(15000,20000,epoch);
  check(snapshot&&snapshot.a[0].t===15000,"same epoch");
  check(h.push(20000,20000)==="out_of_order","duplicate state; aggregate same-time events before push");
  check(h.push(25000,15000)==="stored","age equality");
  check(h.push(26000,15000)==="unusable","stale real gyro");
  check(!h.pair(15000,20000,epoch),"stale epoch");
  check(h.push(27000,25000)==="wait_real_gyro","do not start on virtual");
  check(h.push(30000,30000)==="stored","resume real gyro");
  const e2=h.epoch;
  check(h.push(35000,35000,false)==="unusable","explicit invalid");
  check(!h.pair(30000,35000,e2),"fault");
  h.resetClock();check(h.push(0,0)==="stored"&&h.epoch!==old,"explicit clock reset");
  check(h.push(10001,10001)==="stored"&&!h.pair(0,10001,h.epoch),"state gap");
  const ring=new ContinuousHistory(128), seed=0x12345678;
  let rng=seed;
  function rand(){rng=(Math.imul(rng,1664525)+1013904223)>>>0;return rng;}
  let t=0, comparisons=0;
  for(let i=0;i<512;i++){
    t+=5000;check(ring.push(t,t)==="stored","ring insert");
    for(let j=0;j<20;j++){
      const x=t-(rand()%700000),y=t-(rand()%700000);
      const a=Math.min(x,y),b=Math.max(x,y);
      const linear=q=>{
        if(q<ring.at(0).t||q>ring.at(ring.count-1).t)return null;
        for(let k=0;k<ring.count;k++){
          const s=ring.at(k);
          if(s.t===q)return [s,s];
          if(s.t>q)return [ring.at(k-1),s];
        }
        return null;
      };
      const l=linear(a),r=linear(b),p=ring.pair(a,b,ring.epoch);
      check(Boolean(p)===Boolean(l&&r&&a<b),"binary vs linear existence");
      if(p)check(JSON.stringify([p.a,p.b])===JSON.stringify([l,r]),"binary vs linear brackets");
      comparisons++;
    }
  }
  check(snapshot.a[0].t===15000&&snapshot.b[1].t===20000,"snapshot copies survive reset");
  return {status:"PASS",randomPairQueries:comparisons,ringInserts:512,seed:"0x12345678",hiddenGyroGapUs:15000,stateStepUs:5000};
}
console.log(JSON.stringify(run()));
