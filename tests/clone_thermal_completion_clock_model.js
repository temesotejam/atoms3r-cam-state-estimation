// #177: deterministic single-owner timing contract model, not the C++ implementation.
function main(){
  const assert=(p,m)=>{if(!p)throw Error(m)};
  // All times are small integer microseconds; no uint64 overflow is modeled.
  // Single serialized owner, valid full axes, stable generation.
  function run(mode,c){
    const {start,delay,gyro,thermal,lag,kind,ok,duplicate}=c;
    const sample=10000, observed=sample-lag, begin=sample+start;
    const end=begin+delay;
    let calls=0, clocks=0, retained=true, consumed=kind==="duplicate";
    let result="rejected", stamp=null;
    if(kind==="old" || (mode==="checked" && (consumed||kind==="closed")))return {calls,clocks,retained,result,stamp};
    if(mode==="checked")clocks++;
    calls++;
    const candidate=ok&&begin>=sample&&begin-sample<=gyro&&begin-observed<=thermal;
    const now=mode==="checked"?end:begin;
    if(mode==="checked")clocks++;
    if(consumed||kind==="closed")return {calls,clocks,retained,result,stamp};
    consumed=true;
    if(candidate&&now>=begin&&now-sample<=gyro&&now-observed<=thermal){
      result="stored";stamp=now;
    }else{result="invalidated";retained=false;}
    if(duplicate){
      if(mode==="legacy")calls++;
      // Same ticket is already consumed; duplicate may not mutate payload.
    }
    return {calls,clocks,retained,result,stamp};
  }
  const totals={cases:0,checks:0,legacyStored:0,checkedStored:0,falseStored:0,checkedFalseStored:0,legacyBuilders:0,checkedBuilders:0,duplicateBuildersSaved:0,clockRegression:0,regressionInvalidated:0,closedBuildersSaved:0};
  for(const start of [0,500,2000,2500])
  for(const delay of [-1,0,100,500,1500,2600,5000])
  for(const gyro of [2500,5000,10000])
  for(const thermal of [2500,5000,10000])
  for(const lag of [0,1000,2000])
  for(const kind of ["current","duplicate","old","closed"])
  for(const ok of [false,true])
  for(const duplicate of [false,true]){
    const c={start,delay,gyro,thermal,lag,kind,ok,duplicate};
    const a=run("legacy",c), b=run("checked",c);
    totals.cases++;
    totals.legacyBuilders+=a.calls; totals.checkedBuilders+=b.calls;
    if(kind==="duplicate" || (kind==="current"&&duplicate))totals.duplicateBuildersSaved+=a.calls-b.calls;
    if(kind==="closed")totals.closedBuildersSaved+=a.calls-b.calls;
    const finishAge=start+delay;
    const valid=delay>=0&&finishAge<=gyro&&finishAge+lag<=thermal;
    if(a.result==="stored"){totals.legacyStored++;if(!valid)totals.falseStored++;}
    if(b.result==="stored"){totals.checkedStored++;if(!valid)totals.checkedFalseStored++;}
    if(kind==="current"&&delay<0){totals.clockRegression++;if(b.result==="invalidated")totals.regressionInvalidated++;}
    const expected=kind!=="current"?"rejected":ok&&valid?"stored":"invalidated";
    assert(b.result===expected,"result");totals.checks++;
    assert(b.result!=="stored"||b.stamp===10000+finishAge,"stamp");totals.checks++;
    assert(kind==="current"||b.calls===0,"preflight");totals.checks++;
    assert(b.result!=="invalidated"||!b.retained,"barrier");totals.checks++;
    assert(b.result!=="rejected"||b.retained,"rejected keeps prior");totals.checks++;
    assert(b.clocks===(kind==="current"?2:0),"clock reads");totals.checks++;
  }
  return totals;
}
console.log(JSON.stringify(main(),null,2));
