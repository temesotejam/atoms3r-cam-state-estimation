// Deterministic host-only queue model; no hardware timing claims.
function sweep(){
  // Synthetic microseconds. All arrivals at one instant precede dispatch.
  // Queue capacity excludes the currently executing event.
  function simulate(events,d,c,cap){
    let q=[],i=0,t=0,finish=d,peak=0,lost=0,maxAge=0,maxIngress=0,done=0,active=null;
    while(i<events.length||q.length||active){
      const arrival=i<events.length?events[i].r:Infinity;
      t=Math.min(arrival,finish);
      if(!Number.isFinite(t))throw Error("deadlock");
      if(finish===t){
        if(active){done++;maxAge=Math.max(maxAge,t-active.s);maxIngress=Math.max(maxIngress,t-active.r);active=null;}
        finish=Infinity;
      }
      while(i<events.length&&events[i].r===t){
        if(q.length===cap)lost++;else q.push(events[i]);
        i++;
      }
      peak=Math.max(peak,q.length);
      if(finish===Infinity&&q.length){active=q.shift();finish=t+c;}
    }
    return {peak,lost,maxAge,maxIngress,done};
  }
  // Independent unbounded oracle: FCFS start recurrence and number not
  // dispatched strictly before each arrival (ties: enqueue before dispatch).
  function oracle(events,d,c){
    const starts=[];let end=d,peak=0,maxAge=0,maxIngress=0;
    for(const e of events){const start=Math.max(end,e.r);starts.push(start);end=start+c;
      maxAge=Math.max(maxAge,end-e.s);maxIngress=Math.max(maxIngress,end-e.r);}
    for(let i=0;i<events.length;i++){
      const t=events[i].r;
      if(i+1<events.length&&events[i+1].r===t)continue;
      let waiting=0;for(let j=0;j<=i;j++)waiting+=starts[j]>=t;
      peak=Math.max(peak,waiting);
    }
    return {peak,maxAge,maxIngress,done:events.length,lost:0};
  }
  let cases=0,checks=0;const rows=[];
  function check(x){checks++;if(!x)throw Error("invariant "+checks);}
  for(const [b,j] of [[0,0],[500,0],[1000,0],[1000,200],[2000,0],[2000,200]])
  for(const d of [0,250,500,1000])for(const c of [50,150,300])for(const prior of [0,2]){
    const row={b,j,d,c,prior,n:0,peak:0,maxAge:0,maxIngress:0,q2:0,q4:0,q8:0,fresh4:0,fresh8:0,ingress4:0};
    for(let g=100;g<=1000;g+=100)for(let a=100;a<=2500;a+=100){
      const events=[];
      for(let k=prior;k>0;k--)events.push({s:-50*k,r:0,type:0});
      for(const [phase,p,type] of [[g,1000,0],[a,2500,1]])for(let s=phase;s<=5000;s+=p){
        const batch=b?Math.ceil(s/b):0;
        const r=b?batch*b+(batch%2?j:0):s;
        events.push({s,r,type});
      }
      events.sort((x,y)=>x.r-y.r||x.s-y.s||x.type-y.type);
      const o=oracle(events,d,c),u=simulate(events,d,c,Infinity);
      check(JSON.stringify(u)===JSON.stringify(o)||Object.keys(o).every(k=>o[k]===u[k]));
      row.peak=Math.max(row.peak,u.peak);row.maxAge=Math.max(row.maxAge,u.maxAge);row.maxIngress=Math.max(row.maxIngress,u.maxIngress);
      for(const cap of [2,4,8]){
        const v=simulate(events,d,c,cap);
        check(v.done+v.lost===events.length&&v.peak<=cap);
        check((v.lost===0)===(u.peak<=cap));
        if(!v.lost)check(v.maxAge===u.maxAge&&v.maxIngress===u.maxIngress&&v.peak===u.peak);
        row["q"+cap]+=v.lost===0;
        if(cap===4||cap===8)row["fresh"+cap]+=v.lost===0&&v.maxAge<=500;
        if(cap===4)row.ingress4+=v.lost===0&&v.maxIngress<=500;
      }
      row.n++;cases++;
    }
    rows.push(row);
  }
  return {cases,checks,rows};
}
if(typeof module!=="undefined" && require.main===module)console.log(JSON.stringify(sweep(),null,2));
