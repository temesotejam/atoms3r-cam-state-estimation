'use strict';
// Synthetic model only: clock samples share the run epoch; no RTOS or atomic guarantees.
function gate(before,after,start,windows,reported,healthy,activeBefore,activeAfter) {
  const period=100000;
  if(!Number.isSafeInteger(before)||!Number.isSafeInteger(after)||!Number.isSafeInteger(start)||before<start||after<before||!activeBefore||!activeAfter) return false;
  const a=Math.floor((before-start)/period), b=Math.floor((after-start)/period);
  return a===b && b>=1 && b<windows && reported===b-1 && healthy;
}
function experiment() {
  const require=(v,msg)=>{if(!v)throw Error(msg);};
  const start=1234567, windows=2047, period=100000;
  const offsets=[-1,0,99999,100000,100001,150000,199999,200000,200001,299999,300000,204599999,204600000,204699999,204700000,204700001];
  let conditions=0,admitted=0,oldFalse=0,cross=0,retired=0,stale=0,maxAge=0;
  for(const x of offsets)for(const y of offsets)for(const w of [-1,0,1,2,2044,2045,2046])for(const good of [false,true])for(const a of [false,true])for(const b of [false,true]){
    const result=gate(start+x,start+y,start,windows,w,good,a,b);
    // Independent interval oracle, using only the report's own interval.
    const close=(w+1)*period, expiry=close+period;
    const expected=w>=0&&w<windows-1&&x>=close&&y>=x&&y<expiry&&good&&a&&b;
    require(result===expected,"interval oracle");
    if(result){++admitted;maxAge=Math.max(maxAge,y-close);}
    if(good&&!result){++oldFalse;if(x>=0&&y>=x&&Math.floor(x/period)!==Math.floor(y/period))++cross;if(!a||!b)++retired;if(w>=0&&y>=expiry)++stale;}
    ++conditions;
  }
  // Single-owner retirement model: stop request never acknowledges an in-flight slot.
  // An already started last slot (due at 97 ms, deadline 100 ms) completes normally.
  let retireCases=0,prematureClose=0,prematureAck=0,lateMisclassified=0,safeViolations=0;
  for(const request of [95,97,98,99,100,101,103,105,110])for(const finish of [98,99,100,101,102,105,110])for(const dispatch of [0,1,3]){
    const started=request>97; // tie: stop request processed first
    const actualFinish=started?finish:request;
    const ack=Math.max(request,actualFinish)+dispatch;
    const late=started&&finish>100;
    const missing=!started;
    const unsafeClose=request+dispatch;
    if(started&&unsafeClose<finish){++prematureClose;++prematureAck;if(late)++lateMisclassified;}
    // owner can close/ACK only once its final record or abandonment is complete.
    const close=ack;
    if(close<actualFinish||ack<request|| (started&&missing)||(!started&&late))++safeViolations;
    ++retireCases;
  }
  require(safeViolations===0,"retirement oracle");
  return {conditions,admitted,oldFalse,cross,retired,stale,maxAge,retireCases,prematureClose,prematureAck,lateMisclassified,safeViolations};
}
if(typeof module!=='undefined'){module.exports={gate,experiment};if(require.main===module)console.log(JSON.stringify(experiment(),null,2));}
