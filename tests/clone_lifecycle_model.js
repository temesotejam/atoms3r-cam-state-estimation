// Research 067: deterministic metadata and covariance-index thought experiment.
// Run: node tests/clone_lifecycle_model.js
function experiment(){
  "use strict";
  // Metadata-only, single-owner contract. No pose integration or wall-clock API.
  class Lifecycle {
    constructor(){this.epoch=1;this.time=0;this.lastSeq=0;this.ref=null;this.pending=null;this.revision=0;}
    advance(t){if(!Number.isSafeInteger(t)||t<this.time)return false;this.time=t;return true;}
    reset(epoch){if(!Number.isSafeInteger(epoch)||epoch<=this.epoch)return false;this.epoch=epoch;this.ref=null;this.pending=null;this.revision=0;return true;}
    changeLinearization(){++this.revision;}
    begin(f){
      if(this.pending||f.epoch!==this.epoch||!Number.isSafeInteger(f.seq)||f.seq<=this.lastSeq||
        !Number.isSafeInteger(f.stamp)||f.stamp<=0||f.stamp!==this.time||
        (this.ref&&f.stamp<=this.ref.stamp))return null;
      this.lastSeq=f.seq;
      const ref=this.ref&&f.stamp-this.ref.stamp<=140000?this.ref:null;
      const ticket={epoch:f.epoch,seq:f.seq,stamp:f.stamp,refSeq:ref?ref.seq:0,refStamp:ref?ref.stamp:0,revision:this.revision,cal:f.cal};
      this.pending=ticket;
      return {...ticket};
    }
    finish(ticket,{captured,usable,accepted,cal,bankSeq,maxInputAge=50000,maxResultAge=50000}){
      const p=this.pending;
      if(!p||ticket.epoch!==p.epoch||ticket.seq!==p.seq)return {status:"unmatched",fuse:false};
      this.pending=null; // matching completion consumes even on rejection
      if(!captured||bankSeq!==p.seq||this.time-p.stamp>maxInputAge){this.ref=null;return {status:"invalidate",fuse:false};}
      const matches=["stamp","refSeq","refStamp","revision","cal"].every(k=>p[k]===ticket[k]);
      const eligible=matches&&p.refSeq!==0&&usable&&this.revision===p.revision&&cal===p.cal&&this.time-p.stamp<=maxResultAge;
      // Promotion independent of successful visual fusion. This means selection
      // of LIVE observation-clone blocks, not copying stale prediction values.
      this.ref={seq:p.seq,stamp:p.stamp};
      return {status:eligible?(accepted?"fuse":"gate"):(p.refSeq?"skip":"seed"),fuse:eligible&&accepted};
    }
  }
  // Exact index maps for covariance augmentation/marginalization, row-major.
  const select=(P,ix)=>ix.map(i=>ix.map(j=>P[i][j]));
  const clone=P=>select(P,[...P.keys(),0,1,2]);
  const promote=P=>select(P,[0,1,2,3,4,5,9,10,11]);
  const marginal=P=>select(P,[0,1,2,3,4,5]);
  let checks=0;
  function check(ok,msg){checks++;if(!ok)throw Error(msg);}
  let seed=67001;const rand=()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};
  let cases=0;
  for(let n=0;n<600;n++){
    const L=Array.from({length:6},()=>Array.from({length:6},()=>rand()-.5));
    const dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
    const gram=A=>A.map(a=>A.map(b=>dot(a,b)));
    let P=gram(L);
    const P9=clone(P);
    check(P9.every((r,i)=>r.every((v,j)=>v===P[i<6?i:i-6][j<6?j:j-6])),"seed copy");
    // Independent latent-factor propagation: current attitude receives bias
    // contribution and a new noise factor; old clone stays unchanged.
    const F=L.map(r=>[...r,0,0,0]);
    const ref=F.slice(0,3).map(r=>r.slice());
    const dt=.005+rand()*.095;
    for(let i=0;i<3;i++){F[i]=F[i].map((v,j)=>v-dt*F[i+3][j]);F[i][6+i]=.001+rand()*.03;}
    const live9=[...F,...ref]; const before=gram(live9);
    const P12=clone(before), latent=[...live9,...F.slice(0,3)];
    const expected=gram(latent);
    check(P12.every((r,i)=>r.every((v,j)=>v===expected[i][j])),"second clone full correlations");
    // Synthetic posterior from latent factors (not a Joseph test); verifies
    // selecting the updated observation clone rather than pre-update copy.
    const post=latent.map((r,i)=>r.map((v,j)=>v+(i+1)*(j+1)*.00001));
    const Ppost=gram(post);
    const Pnext=promote(Ppost), independent=gram([...post.slice(0,6),...post.slice(9)]);
    check(Pnext.every((r,i)=>r.every((v,j)=>v===independent[i][j])),"posterior promotion");
    check(marginal(Pnext).every((r,i)=>r.every((v,j)=>v===Ppost[i][j])),"discard preserves current");
    cases++;
  }
  let schedules=0,fused=0,late=0;
  for(const delay of [0,1000,10000,30000,50000,50001,80000])
  for(const captured of [false,true])
  for(const usable of [false,true])
  for(const accepted of [false,true])
  for(const mismatch of ["none","epoch","revision","ticket","cal","bank"])
  for(const resultAge of [20000,50000]){
    const m=new Lifecycle();m.advance(100000);
    const f0=m.begin({epoch:1,seq:1,stamp:100000,cal:1});
    check(f0&&m.finish(f0,{captured:true,usable:false,accepted:false,cal:1,bankSeq:1}).status==="seed","seed");
    m.advance(133333);
    check(m.begin({epoch:1,seq:2,stamp:133332,cal:1})===null,"past clone forbidden");late++;
    const f=m.begin({epoch:1,seq:2,stamp:133333,cal:1});
    check(f&&f.refSeq===1,"pair");
    check(m.begin({epoch:1,seq:3,stamp:133333,cal:1})===null,"one outstanding");
    m.advance(133333+delay);
    if(mismatch==="epoch")m.reset(2);
    if(mismatch==="revision")m.changeLinearization();
    if(mismatch==="ticket")f.refStamp++;
    const args={captured,usable,accepted,cal:mismatch==="cal"?2:1,bankSeq:mismatch==="bank"?1:2,maxResultAge:resultAge};
    const r=m.finish(f,args);
    const should=mismatch==="none"&&captured&&usable&&accepted&&delay<=resultAge&&delay<=50000;
    check(r.fuse===should,"fusion eligibility");
    if(should)fused++;
    const refShould=mismatch!=="epoch"&&mismatch!=="bank"&&captured&&delay<=50000;
    check(refShould?(m.ref&&m.ref.seq===2):m.ref===null,"promotion or invalidate");
    const before=JSON.stringify(m.ref);
    check(!m.finish(f,args).fuse&&JSON.stringify(m.ref)===before,"duplicate inert");
    schedules++;
  }
  // Epoch reset plus old completion cannot consume a new pending ticket.
  const m=new Lifecycle();m.advance(100);const old=m.begin({epoch:1,seq:1,stamp:100,cal:1});
  m.reset(2);m.advance(200);const fresh=m.begin({epoch:2,seq:2,stamp:200,cal:1});
  check(m.finish(old,{captured:true,usable:true,accepted:true,cal:1,bankSeq:1}).status==="unmatched","old epoch completion");
  check(m.finish(fresh,{captured:true,usable:false,accepted:false,cal:1,bankSeq:2}).status==="seed","new pending survives");
  return {cases,schedules,fused,late,checks};
}
console.log(JSON.stringify(experiment()));
