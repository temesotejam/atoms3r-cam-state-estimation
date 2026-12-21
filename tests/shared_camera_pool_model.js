// Serialized ownership model, not firmware or a thread-safety test.
function run() {
  // Single-writer, serialized metadata reference; bytes copied outside the metadata lock
  // only while the writer owns an unpublished slot. Not a concurrent implementation.
  class Pool {
    constructor(n, clients) {
      this.slots=Array.from({length:n},()=>({seq:0, bytes:0}));
      this.readers=Array(clients).fill(-1);
      this.latest=-1;this.writing=-1;this.seq=0;this.drops=0;
    }
    begin() {
      if(this.writing!==-1) throw Error("writer reentry");
      const i=this.slots.findIndex((_,i)=>i!==this.latest&&!this.readers.includes(i));
      if(i<0){this.drops++;return false;}
      this.writing=i;return true;
    }
    finish(){
      if(this.writing<0)throw Error("no reservation");
      const i=this.writing;
      this.slots[i]={seq:++this.seq,bytes:this.seq*13};
      this.latest=i;this.writing=-1;
    }
    acquire(c) {
      if(this.readers[c]!==-1||this.latest<0)return false;
      this.readers[c]=this.latest;return true;
    }
    release(c){if(this.readers[c]<0)return false;this.readers[c]=-1;return true;}
    read(c){return this.readers[c]<0?null:{...this.slots[this.readers[c]]};}
  }
  function check(v,msg){if(!v)throw Error(msg);}
  function explore(n,depth){
    let nodes=0, drops=0, publishes=0;
    function walk(p,d){
      nodes++;
      if(!d)return;
      const actions=[["begin"],["finish"],["acquire",0],["acquire",1],["release",0],["release",1]];
      for(const [act,c] of actions){
        if(act==="begin"&&p.writing>=0||act==="finish"&&p.writing<0)continue;
        const q=Object.assign(new Pool(n,2),JSON.parse(JSON.stringify(p)));
        const prior=[p.read(0),p.read(1)];
        const ret=q[act](c);
        if(act==="begin"&&!ret)drops++;
        if(act==="finish")publishes++;
        for(let k=0;k<2;k++){
          if(prior[k]&&!(act==="release"&&c===k))
            check(JSON.stringify(prior[k])===JSON.stringify(q.read(k)),"leased frame modified");
          check(q.writing<0||q.readers[k]!==q.writing,"writer aliases reader");
        }
        check(q.writing<0||q.writing!==q.latest,"writer aliases publication");
        walk(q,d-1);
      }
    }
    walk(new Pool(n,2),depth);
    return {n,depth,nodes,drops,publishes};
  }
  const b=explore(4,7);
  check(b.drops===0,"4 slots should not block for two leases");
  const stalled=n=>{
    const p=new Pool(n,2);
    const publish=()=>{check(p.begin(),"unexpected drop");p.finish();};
    publish();p.acquire(0);publish();p.acquire(1);publish();
    const before=[p.read(0),p.read(1)];
    for(let i=0;i<300;i++){if(p.begin())p.finish();}
    check(JSON.stringify(before)===JSON.stringify([p.read(0),p.read(1)]),"stalled lease modified");
    return {published:p.seq,drops:p.drops};
  };
  const three=stalled(3),four=stalled(4);
  check(three.published===3&&three.drops===300,"3-slot counterexample");
  check(four.published===303&&four.drops===0,"stalled consumers blocked writer");
  return {b,three,four,payloadBytes:{y8:4*160*120,yuv422:4*160*120*2},copyBytesPerSecond:2*160*120*30};
}
console.log(JSON.stringify(run(),null,2));
