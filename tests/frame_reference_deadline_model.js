'use strict';
// Host model only; no firmware or exposure calibration.
function makeGate({minPair=0,maxPair=140000,maxInputAge=50000,maxResultAge=50000}={}) {
  // All times are integer microseconds on one monotonic clock, not calibrated exposure.
  const pos=x=>Number.isSafeInteger(x)&&x>0;
  if(!Number.isSafeInteger(minPair)||minPair<0||!pos(maxPair)||minPair>maxPair||!pos(maxInputAge)||!pos(maxResultAge)) throw Error("config");
  let lastSeq=0,lastStamp=0,ref=null,pending=null,latest=null,lastPublished=0;
  function begin(f,now,epoch) {
    if(pending) return {status:"busy"};
    if(!pos(f.seq)||f.seq<=lastSeq) return {status:"sequence"};
    lastSeq=f.seq; latest=null;
    if(!pos(f.stamp)||!pos(f.received)||!pos(now)||f.stamp>f.received||f.received>now||f.stamp<=lastStamp) {ref=null;return {status:"time"};}
    lastStamp=f.stamp;
    if(!pos(epoch)||now-f.stamp>maxInputAge) {ref=null;return {status:!pos(epoch)?"epoch":"input_stale"};}
    if(ref&&ref.epoch!==epoch) ref=null;
    if(ref&&f.stamp-ref.stamp<minPair) return {status:"skip"};
    const prev=ref;
    const pair=prev&&f.stamp-prev.stamp<=maxPair;
    // Before touching the single bank, consume this frame exactly once.
    pending=Object.freeze({status:pair?"candidate":"seed",seq:f.seq,stamp:f.stamp,epoch,refSeq:pair?prev.seq:0,refStamp:pair?prev.stamp:0});
    return pending;
  }
  function finish(token,captured,now,epoch) {
    if(!pending||pending!==token) return null;
    pending=null;
    // A partial/failed recapture may already have overwritten slots: never reuse.
    if(!captured||epoch!==token.epoch||!pos(now)||now<token.stamp||now-token.stamp>maxInputAge) {ref=null;return null;}
    ref={seq:token.seq,stamp:token.stamp,epoch};
    if(token.status!=="candidate") return null;
    latest=token;
    return token;
  }
  function publish(token,now,epoch) {
    if(!token||latest!==token||token.seq<=lastPublished||epoch!==token.epoch||!pos(now)||now<token.stamp||now-token.stamp>maxResultAge) return false;
    lastPublished=token.seq;latest=null;return true;
  }
  function reset(){ref=null;pending=null;latest=null;} // sequence/time remain monotonic within service lifetime
  return {begin,finish,publish,reset};
}
function runTests() {
  let checks=0;
  const check=(c,msg)=>{checks++;if(!c)throw Error(msg);};
  const f=(seq,stamp,delay=20000)=>({seq,stamp,received:stamp+delay});
  const old=(dt,d)=>dt+d<=100000 && d<=100000 && dt<=100000;
  const matrix=[];
  for(const hz of [10,20,30])for(const delay of [0,10000,20000,40000,50000,60000]){
    const dt=Math.round(1e6/hz);let g=makeGate(),admitted=0,legacy=0;
    for(let i=1;i<=101;i++){
      const frame=f(i,1000000+i*dt,delay),now=frame.received;
      const t=g.begin(frame,now,1);
      if(t.status==="candidate"||t.status==="seed"){
        if(t.status==="candidate"){admitted++;check(t.refSeq===i-1,"reference");}
        const result=g.finish(t,true,now,1);
        if(result)check(g.publish(result,now,1),"publish");
      }
      if(i>1&&old(dt,delay))legacy++;
    }
    check(admitted===(delay<=50000?100:0),"matrix");
    matrix.push({hz,delay_ms:delay/1000,legacy,new:admitted});
  }
  let g=makeGate(), a=f(1,1000000),b=f(2,1100000);
  let t=g.begin(a,a.received,1);check(t.status==="seed","seed");
  check(g.begin(b,b.received,1).status==="busy","busy");
  check(g.finish(t,true,a.received,1)===null,"seed finish");
  check(g.begin(a,a.received,1).status==="sequence","duplicate");
  t=g.begin(b,b.received,1);check(t.status==="candidate"&&t.refSeq===1,"pair");
  check(g.finish(t,false,b.received,1)===null,"partial failure");
  let c=f(3,1200000);t=g.begin(c,c.received,1);check(t.status==="seed","no mixed bank");g.finish(t,true,c.received,1);
  let d=f(4,1300000);t=g.begin(d,d.received,2);check(t.status==="seed","epoch change");g.finish(t,true,d.received,2);
  let e=f(5,1400000);t=g.begin(e,e.received,2);check(g.finish(t,true,e.received,3)===null,"epoch during work");
  let h=f(6,1500000);t=g.begin(h,h.received,3);check(t.status==="seed","epoch reseed");g.finish(t,true,h.received,3);
  let j=f(7,1600000);t=g.begin(j,j.received,3);let res=g.finish(t,true,j.received,3);
  check(!g.publish(res,j.stamp+50001,3),"expired result");
  check(!g.publish(res,j.received,4),"wrong epoch");check(g.publish(res,j.received,3),"valid result");check(!g.publish(res,j.received,3),"duplicate result");
  let k=f(8,1700000);t=g.begin(k,k.received,3);res=g.finish(t,true,k.received,3);
  let l=f(9,1800000);t=g.begin(l,l.received,3);check(!g.publish(res,l.received,3),"superseded");g.reset();check(g.finish(t,true,l.received,3)===null,"reset pending");
  g=makeGate({minPair:90000});
  a=f(1,1000000);t=g.begin(a,a.received,1);g.finish(t,true,a.received,1);
  b=f(2,1033333);check(g.begin(b,b.received,1).status==="skip","decimate 1");
  c=f(3,1066666);check(g.begin(c,c.received,1).status==="skip","decimate 2");
  d=f(4,1100000);t=g.begin(d,d.received,1);check(t.status==="candidate"&&t.refSeq===1,"decimated ref matches bank");g.finish(t,true,d.received,1);
  e=f(5,1300000);t=g.begin(e,e.received,1);check(t.status==="seed","gap reseed");
  check(g.finish(t,true,e.stamp+50001,1)===null,"capture late");
  h=f(6,1400000);t=g.begin(h,h.received,1);check(t.status==="seed","late invalidates");
  g.finish(t,true,h.received,1);
  j=f(7,1400000);check(g.begin(j,j.received,1).status==="time","duplicate time");
  k=f(8,1500000);t=g.begin(k,k.received,1);check(t.status==="seed","bad time invalidates");
  g.finish(t,true,k.received,1);
  return {checks,matrix};
}
console.log(JSON.stringify(runTests(),null,2));
