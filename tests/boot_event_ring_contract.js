"use strict";
// Single-owner contract model, not target implementation. No external dependencies.
const MAX=(1n<<64n)-1n;
class Ring {
  constructor(cap,epoch,first){this.cap=cap;this.slots=new Array(cap);this.epoch=epoch;this.next=first;this.size=0;this.last=null;this.bad=false;}
  cursor(){return {epoch:this.epoch,next:this.next};}
  push(e){
    if(e.epoch!==this.epoch)return false; // stale producer cannot poison active epoch
    if(this.bad)return false;
    if(e.seq!==this.next||this.next===MAX||(this.last!==null&&e.t<this.last)){
      this.bad=true;return false;
    }
    this.slots[Number(this.next%BigInt(this.cap))]={...e};
    this.next++;this.size=Math.min(this.cap,this.size+1);this.last=e.t;return true;
  }
  // Both cursors denote boundaries BEFORE the next event, not event times.
  // expectedEnd is independently supplied by the owner, not inferred from this ring.
  replay(start,expectedEnd){
    if(this.bad||start.epoch!==this.epoch||expectedEnd.epoch!==this.epoch||
       expectedEnd.next!==this.next||start.next>expectedEnd.next||
       start.next<this.next-BigInt(this.size))return null;
    const out=[];
    for(let n=start.next;n<expectedEnd.next;n++){
      const e=this.slots[Number(n%BigInt(this.cap))];
      if(!e||e.seq!==n||e.epoch!==this.epoch)return null;
      out.push({...e});
    }
    return out;
  }
}
function run(){
  let checks=0,queries=0,ok=0,reject=0,equalAmbiguous=0,maxRetained=0;
  const check=(v)=>{checks++;if(!v)throw Error("assert "+checks);};
  for(const cap of [1,2,4,8,16,32,64])
  for(const first of [0n,100n,MAX-130n])
  for(let count=0;count<=2*cap+2;count++){
    const r=new Ring(cap,7n,first), all=[];
    for(let i=0;i<count;i++){
      const e={epoch:7n,seq:first+BigInt(i),t:1000000n+BigInt(Math.floor(i/2))*1000n,kind:i%2,v:i};
      all.push(e);check(r.push(e));
    }
    maxRetained=Math.max(maxRetained,r.size);
    for(let start=0;start<=count+1;start++)
    for(const delta of [-1,0,1]){
      queries++;
      const begin={epoch:7n,next:first+BigInt(start)};
      const end={epoch:7n,next:first+BigInt(count+delta)};
      const result=r.replay(begin,end);
      const valid=delta===0&&start<=count&&start>=Math.max(0,count-cap);
      check((result!==null)===valid);
      if(valid){
        ok++;check(result.length===count-start);
        for(let j=0;j<result.length;j++)check(result[j].seq===all[start+j].seq&&result[j].kind===all[start+j].kind&&result[j].v===all[start+j].v);
        if(start>0&&start<count&&all[start-1].t===all[start].t)equalAmbiguous++;
      }else reject++;
    }
    check(r.replay({epoch:6n,next:r.next},r.cursor())===null);
    check(r.replay(r.cursor(),{epoch:8n,next:r.next})===null);
  }
  // At the ready boundary, an equal-time accel may still follow the seed gyro.
  const r=new Ring(32,1n,0n);
  const start=r.cursor();
  check(r.push({epoch:1n,seq:0n,t:10n,kind:1,v:5}));
  check(r.replay(start,{epoch:1n,next:2n})===null); // trailing missing event
  check(!r.push({epoch:0n,seq:1n,t:10n,kind:0,v:0}));
  check(r.replay(start,r.cursor()).length===1);
  check(!r.push({epoch:1n,seq:2n,t:11n,kind:0,v:1})); // hole
  check(r.replay(start,r.cursor())===null);
  check(!r.push({epoch:1n,seq:1n,t:11n,kind:0,v:1})); // cannot heal silently
  for(const mode of ["duplicate","reverse","overflow"]){
    const a=new Ring(2,2n,mode==="overflow"?MAX-1n:0n);
    const b=a.cursor();
    check(a.push({epoch:2n,seq:a.next,t:10n,kind:0,v:0}));
    check(!a.push({epoch:2n,seq:mode==="duplicate"?a.next-1n:a.next,t:mode==="reverse"?9n:10n,kind:1,v:1}));
    check(a.replay(b,a.cursor())===null);
  }
  // Explicit new epoch creates a distinct domain even with same sequence.
  const newer=new Ring(32,2n,0n);
  check(newer.replay(start,newer.cursor())===null);
  return {checks,queries,ok,reject,equalAmbiguous,maxRetained};
}
if(typeof module!=="undefined")module.exports={Ring,run};
if(typeof require!=="undefined"&&require.main===module)console.log(JSON.stringify(run()));
