// Integer synthetic timing model; no firmware execution.
function verify(){
  let cases=0,naive=0,frozen=0;
  for(let t=70;t<=110;t++)for(let d=0;d<=20;d++)for(let c=0;c<=10;c++){
    const pub=t+d;cases++;
    if(pub>100 && t<100+c-20)naive++;
    if(pub>100 && t<100-20)frozen++;
  }
  if(frozen!==0||naive===0)throw Error("horizon race");
  let qCases=0,eligibleLost=0,retainedLost=0;
  // A previously received older notice is pending. A younger notice
  // arrives before the older one's horizon. Compare replacing it or holding it.
  for(const period of [33333,100000])for(let lag=10000;lag<=50000;lag+=1000)
  for(let oldDelay=0;oldDelay<=24000;oldDelay+=1000)
  for(let newDelay=0;newDelay<=24000;newDelay+=1000){
    if(oldDelay>lag)continue;
    const younger=period+newDelay;
    if(younger>lag||younger<oldDelay)continue;
    qCases++;
    // At wall=lag the old capture at t=0 is eligible, younger is not.
    if(period>0)eligibleLost++;
    if(!(oldDelay<=lag))retainedLost++;
  }
  if(!qCases||eligibleLost!==qCases||retainedLost!==0)throw Error("retention");
  return {cases,naive,frozen,qCases,eligibleLost,retainedLost};
}
console.log(verify());
