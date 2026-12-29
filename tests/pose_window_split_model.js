function run() {
  'use strict';
  const assert=(x,m)=>{if(!x)throw Error(m)};
  // 11-bit non-reused window ID, 3 x 7-bit counts.
  const pack=(w,a,b,c=0)=>(((w+1)<<21)|(c<<14)|(b<<7)|a)>>>0;
  const decode=(x,w)=>w>=0&&w<2047&&(x>>>21)===w+1?
      [x&127,(x>>>7)&127,(x>>>14)&127]:null;
  // Missing, late (regardless of logical result), timely reject,
  // timely usable with unknown / stale / fresh source age.
  class Ledger {
    constructor(ticks,windows=50) {
      assert(ticks>=2&&ticks<=127&&windows>=1&&windows<=2047,'bounds');
      Object.assign(this,{ticks,windows,next:0,t:0,q:0,n:[0,0,0,0,0]});
    }
    record(k,state) {
      if(!Number.isInteger(k)||k<this.next||k>=this.ticks*this.windows||
         !Number.isInteger(state)||state<1||state>5)return false;
      const w=Math.floor(k/this.ticks);
      if(w!==Math.floor(this.next/this.ticks))this.n.fill(0);
      const n=this.n;
      n[0]++; if(state>=2)n[1]++; if(state>=3)n[2]++;
      if(state>=4)n[3]++; if(state===5)n[4]++;
      this.next=k+1;
      if(this.next%this.ticks===0) {
        this.q=pack(w,n[2],n[3],n[4]);
        this.t=pack(w,n[0],n[1]);
        n.fill(0);
      }
      return true;
    }
  }
  function read(t,q,w,ticks) {
    const a=decode(t,w),b=decode(q,w);
    if(!a||a[2]!==0||a[0]>ticks||a[1]>a[0])return {timing:null,quality:null};
    const timing={skip:ticks-a[0],late:a[0]-a[1],onTime:a[1]};
    const quality=b&&b[0]<=a[1]&&b[1]<=b[0]&&b[2]<=b[1]?
      {usable:b[0],reject:a[1]-b[0],unknown:b[0]-b[1],stale:b[1]-b[2],fresh:b[2]}:null;
    return {timing,quality};
  }
  const healthy=r=>r.timing!==null&&r.timing.skip===0&&r.timing.late===0;
  const eq=(a,b)=>JSON.stringify(a)===JSON.stringify(b);
  let exhaustive=0;
  for(const ticks of [3,4])for(let code=0;code<6**ticks;code++) {
    const l=new Ledger(ticks,3),s=[];
    let x=code;
    for(let k=0;k<ticks;k++,x=Math.floor(x/6)){
      s.push(x%6);if(x%6)assert(l.record(k,x%6),'record');
    }
    const r=read(l.t,l.q,0,ticks);
    const count=(pred)=>s.filter(pred).length;
    if(s[ticks-1]===0)assert(!r.timing&&!r.quality,'missing final');
    else{
      assert(eq(r.timing,{skip:count(v=>v===0),late:count(v=>v===1),onTime:count(v=>v>=2)}),'timing');
      assert(eq(r.quality,{usable:count(v=>v>=3),reject:count(v=>v===2),
        unknown:count(v=>v===3),stale:count(v=>v===4),fresh:count(v=>v===5)}),'quality');
      assert(healthy(r)===s.every(v=>v>=2),'admission');
    }
    assert(!read(l.t,l.q,1,ticks).timing,'unpublished window');
    for(let k=2*ticks;k<3*ticks;k++)assert(l.record(k,5),'recovery');
    assert(healthy(read(l.t,l.q,2,ticks)),'recovered');
    assert(!read(l.t,l.q,0,ticks).timing,'old replay');
    assert(!l.record(3*ticks-1,5)&&!l.record(3*ticks,5),'duplicate/range');
    exhaustive++;
  }
  let mixed=0;
  for(const tw of [-1,0,1,2])for(const qw of [-1,0,1,2])for(const w of [0,1,2]){
    const r=read(tw<0?0:pack(tw,100,100),qw<0?0:pack(qw,80,70,60),w,100);
    assert(healthy(r)===(tw===w),'timing independence');
    assert(Boolean(r.quality)===(tw===w&&qw===w),'no cross-window quality');
    mixed++;
  }
  assert(decode(pack(2046,127,127,127),2046).every(v=>v===127),'max encoding');
  assert(!decode(0,2047)&&!decode(0,0),'no wrap');
  assert(!read(pack(0,99,100),pack(0,80,70,60),0,100).timing,'invalid timing');
  assert(!read(pack(0,100,100),pack(0,80,81,60),0,100).quality,'invalid quality');
  let phaseSlots=0,rejects=0,strictBlocked=0,timingBlocked=0,fresh=0;
  for(let phase=0;phase<2500;phase++){
    const l=new Ledger(100);
    let expectedReject=0,expectedFresh=0;
    for(let k=0;k<100;k++){
      const age=((k*1000-phase)%2500+2500)%2500;
      const reject=age+100>=2500;
      const isFresh=age+100<=1500;
      l.record(k,reject?2:isFresh?5:4);
      expectedReject+=Number(reject);
      expectedFresh+=Number(!reject&&isFresh);
      phaseSlots++;
    }
    const r=read(l.t,l.q,0,100);
    assert(r.quality.reject===expectedReject&&r.quality.fresh===expectedFresh,'phase counts');
    assert(expectedReject===0||expectedReject===20,'phase fixture');
    strictBlocked+=Number(r.quality.usable!==100);
    timingBlocked+=Number(!healthy(r));
    rejects+=expectedReject;fresh+=expectedFresh;
  }
  assert(strictBlocked===500&&timingBlocked===0&&rejects===10000,'phase totals');
  // A late rejected slot must count as late, unlike old diagnostic late counter.
  const l=new Ledger(100);
  for(let k=0;k<100;k++)l.record(k,k===0?1:5);
  assert(!healthy(read(l.t,l.q,0,100)),'late reject blocks optional work');
  return {exhaustive,mixed,phaseSlots,rejects,strictBlocked,timingBlocked,fresh};
}
console.log(JSON.stringify(run()));
