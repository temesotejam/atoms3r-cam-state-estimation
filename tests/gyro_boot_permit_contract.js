// #272: host-only deterministic contract experiment; milliseconds, synthetic inputs.
function run() {
  const minWindow=2000, maxWindow=3000, receiptTTL=100;
  let checks=0;
  function check(ok,msg){++checks;if(!ok)throw new Error(msg);}
  class Permit {
    constructor(epoch){this.epoch=epoch;this.last=0;this.active=null;}
    reset(epoch){if(epoch<=this.epoch)throw new Error("epoch reuse");this.epoch=epoch;this.last=0;this.active=null;}
    cancel(){this.active=null;}
    begin(p,now){
      if(this.active || p.epoch!==this.epoch || !Number.isSafeInteger(p.seq) || p.seq<=this.last ||
        ![p.lo,p.hi,now].every(x=>Number.isSafeInteger(x)&&x>=0) ||
        now<p.lo || now-p.lo>receiptTTL || p.hi<now || p.hi-now<minWindow)return false;
      this.last=p.seq; // consume on accepted start, even if later cancelled
      this.active={lo:now,hi:p.hi};
      return true;
    }
    finish(first,last,now,ready){
      const a=this.active;this.active=null;
      return !!(a && ready && [first,last,now].every(Number.isSafeInteger) &&
        first>=a.lo && last>=first && last-first>=minWindow &&
        last-a.lo<=maxWindow && now>=last && now-a.lo<=maxWindow && now<=a.hi);
    }
  }
  const stats={cases:0,legacyAccept:0,scopedAccept:0,legacyContractViolation:0,scopedContractViolation:0,physicalFalseAccept:0,scopedPhysicalFalseAccept:0,valid:0};
  for(const ep of [1,2,3])for(const seq of [0,1,2,3])
  for(const lo of [899,900,1000,1001])for(const hi of [2999,3000,3020,3200,4000])
  for(const first of [999,1000,1010])for(const dur of [1999,2000,2010,3000])
  for(const delay of [0,20,200])for(const event of ["none","cancel","reset"])
  for(const ready of [false,true])for(const physical of [false,true]){
    const p=new Permit(2); p.last=1;
    const token={epoch:ep,seq,lo,hi}, start=1000,last=first+dur,now=last+delay;
    const began=p.begin(token,start);
    if(event==="cancel")p.cancel();
    if(event==="reset")p.reset(3);
    const accepted=p.finish(first,last,now,ready);
    // Independent declarative conjunction for the complete transaction.
    const valid=ep===2 && seq>1 && lo>=900 && lo<=1000 && hi>=3000 &&
      first>=1000 && dur>=2000 && now<=Math.min(4000,hi) &&
      event==="none" && ready;
    // Receipt-only surrogate: same acquisition quality/time, no source epoch,
    // token sequence, coverage or revocation. Not exact main.cpp.
    const legacy=ready && first>=1000 && dur>=2000 && last<=4000;
    ++stats.cases;
    stats.valid+=+valid;stats.legacyAccept+=+legacy;stats.scopedAccept+=+accepted;
    stats.legacyContractViolation+=+(legacy&&!valid);
    stats.scopedContractViolation+=+(accepted&&!valid);
    stats.physicalFalseAccept+=+(legacy&&!physical);
    stats.scopedPhysicalFalseAccept+=+(accepted&&!physical);
    check(accepted===valid,"contract mismatch");
    check(p.active===null,"active leaked");
    check(event==="reset" ? p.last===0 : p.last===(began?seq:1),"consumption mismatch");
  }
  let replayChecks=0;
  for(const result of ["success","qualityFailure","cancel","reset"]) {
    const p=new Permit(2),a={epoch:2,seq:7,lo:1000,hi:4000};
    check(p.begin(a,1000),"first start");++replayChecks;
    check(!p.begin(a,1000),"active duplicate");++replayChecks;
    if(result==="cancel")p.cancel();
    if(result==="reset")p.reset(3);
    check(p.finish(1000,3000,3000,result==="success")===(result==="success"),"first finish");++replayChecks;
    // time still inside grant receipt TTL in this synthetic replay probe:
    // use a separate start/cancel timeline below for delayed replays.
    check(!p.begin(a,3000),"late old token");++replayChecks;
    const e=result==="reset"?3:2;
    check(p.begin({epoch:e,seq:8,lo:3000,hi:6000},3000),"fresh token");++replayChecks;
    check(p.finish(3000,5000,5000,true),"fresh finish");++replayChecks;
  }
  const p=new Permit(2);
  check(p.begin({epoch:2,seq:7,lo:1000,hi:4000},1000),"start for immediate replay");++replayChecks;
  p.cancel();
  check(!p.begin({epoch:2,seq:7,lo:1000,hi:4000},1050),"replay after cancel within TTL");++replayChecks;
  check(!p.begin({epoch:1,seq:999,lo:1050,hi:4050},1050),"old epoch");++replayChecks;
  check(p.begin({epoch:2,seq:8,lo:1050,hi:4050},1050),"invalid high seq did not poison");++replayChecks;
  check(!p.finish(1050,3050,4051,true),"expired at commit");++replayChecks;
  check(!p.begin({epoch:2,seq:8,lo:1050,hi:4050},1100),"consumed seq remains used");++replayChecks;
  return {stats,replayChecks,checks};
}
if (typeof module !== 'undefined') { module.exports = run; if (require.main === module) console.log(JSON.stringify(run(), null, 2)); }
