// #240: identical-input quality-only ablation. Run: node tests/gyro_block_quality_ablation.js
const result = (function study(){
 const F=Math.fround,U=(1n<<64n)-1n;let seed=240;const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
 const assert=(x,m)=>{if(!x)throw Error(m)};
 const min=(a,b)=>a<b?a:b,max=(a,b)=>a>b?a:b;
 const fail=(s,q=0)=>({s,n:0,q}),ok=(n,q)=>({s:"ok",n,q});
 const count=()=>({raw:0,skip:0,search:0,block:0,headers:0});
 const same=(a,b)=>a.s===b.s&&a.n===b.n&&a.q===b.q;
 function quality(a,b,lo,hi,g,age){
  const dt=b.t-a.t;
  if(b.broken||dt>g)return fail("gap");
  const q=a.obs===0n?3:hi-a.obs>age?2:1;
  const alpha=F(F(Number(lo-a.t+hi-a.t))/F(2*F(Number(dt))));
  for(let j=0;j<3;j++){
   const w=F(F(F(F(1-alpha)*a.w[j])+F(alpha*b.w[j]))-a.bias[j]);
   if(!Number.isFinite(w))return fail("sample");
  }
  return ok(1,q);
 }
 const empty=()=>({maxDt:0n,maxAge:0n,missing:false,broken:false,invalid:false});
 function history(N,K){
  // N intervals, N+1 raw samples. IDs bounded by Number in this finite model.
  let epoch=0n,head=-1,ring=Array(N+1),blocks=Array(Math.ceil(N/K)+1),cur=empty();
  const oldest=()=>Math.max(0,head-N);
  const get=i=>ring[i%(N+1)];
  function reset(e){if(e===0n||e<=epoch||e>U)return false;epoch=e;head=-1;cur=empty();return true;}
  function push(e,r){
   const prev=head<0?null:get(head);
   if(!epoch||e!==epoch||r.t<=0n||r.t>U||r.obs<0n||r.obs>r.t||(prev&&r.t<=prev.t)||
      r.w.some(x=>!Number.isFinite(x))||r.bias.some(x=>!Number.isFinite(x)||(!r.obs&&x!==0))||
      (prev&&(r.obs<prev.obs||(r.obs===prev.obs&&r.bias.some((x,j)=>x!==prev.bias[j])))))return false;
   const id=++head;ring[id%(N+1)]={...r,id};
   if(prev){
    cur.maxDt=max(cur.maxDt,r.t-prev.t);cur.broken||=r.broken;
    cur.missing||=!prev.obs;if(prev.obs)cur.maxAge=max(cur.maxAge,r.t-prev.obs);
    cur.invalid||=quality(prev,r,prev.t,r.t,U,U).s==="sample";
    if(id%K===0){let k=id/K;blocks[(k-1)%blocks.length]={...cur,k,epoch};cur=empty();}
   }
   return true;
  }
  function query(mode,e,s,t,g,age,strict,c){
   if(!epoch||e!==epoch)return fail("epoch");
   if(s<=0n||t<s||t>U||g<=0n||g>20000n||age<=0n)return fail("time");
   if(head<1)return fail("count");
   if(s<get(oldest()).t)return fail("stale");if(t>get(head).t)return fail("wait");
   if(s===t)return ok(0,0);
   let i=oldest()+1,n=0,q=0,reached=s;
   if(mode!=="linear"){let l=i,u=head;while(l<u){const m=l+Math.floor((u-l)/2);c.search++;if(get(m).t>s)u=m;else l=m+1;}i=l;}
   for(;i<=head&&reached<t;){
    const a=get(i-1),b=get(i);const lo=max(s,a.t),hi=min(t,b.t);
    if(hi<=lo){c.skip++;i++;continue;}
    if(lo!==reached)return fail("gap");
    if(mode==="block"&&(i-1)%K===0&&lo===a.t&&i+K-1<=head){
     c.headers++;const end=get(i+K-1);
     if(end.t<=t){
      c.block++;const k=(i-1)/K+1,v=blocks[(k-1)%blocks.length];
      if(v&&v.k===k&&v.epoch===epoch&&!v.broken&&!v.invalid&&v.maxDt<=g){
       n+=K;q=Math.max(q,v.missing?3:v.maxAge>age?2:1);reached=end.t;i+=K;continue;
      }
     }
    }
    c.raw++;const v=quality(a,b,lo,hi,g,age);if(v.s!=="ok")return v;
    n++;q=Math.max(q,v.q);reached=hi;i++;
   }
   if(reached!==t)return fail("gap");return strict&&q>=2?fail("temperature",q):ok(n,q);
  }
  return {reset,push,query,get,oldest,get head(){return head}};
 }
 const stats={},all={queries:0,comparisons:0,rejectedPushes:0,nearMaxQueries:0};
 const Ks=[4,8,16];
 function agg(){return {n:0,linear:0,binary:0,block:0,search:0,raw:0,blockChecks:0,headers:0,maxBlock:0,maxBinary:0}}
 const visits=c=>c.raw+c.skip+c.search+c.block;
 for(const hz of [200,1000])for(const mixed of [false,true]){
  const N=hz===200?25:125,hs=Ks.map(K=>history(N,K));
  const group={};for(const K of Ks)group[K]={latest:agg(),short:agg(),all:agg()};stats[`${hz}/${mixed?"mixed":"nominal"}`]=group;
  for(let ei=1;ei<=2;ei++){
   const e=BigInt(ei),near=ei===2;
   let t=near?U-4000000n:1000000n,obs=0n,bias=[0,0,0];
   hs.forEach(h=>assert(h.reset(e),"reset"));
   const compare=(s,end,g,age,strict,kind)=>{
    const args=[e,s,end,g,age,strict],c=count(),base=hs[0].query("linear",...args,c),d=count(),bin=hs[0].query("binary",...args,d);
    assert(same(base,bin),"binary mismatch");all.queries++;if(near)all.nearMaxQueries++;
    for(let j=0;j<3;j++){
     const z=count(),b=hs[j].query("block",...args,z);assert(same(base,b),"block mismatch");all.comparisons++;
     const add=a=>{a.n++;a.linear+=visits(c);a.binary+=visits(d);a.block+=visits(z);a.search+=z.search;a.raw+=z.raw;a.blockChecks+=z.block;a.headers+=z.headers;a.maxBlock=Math.max(a.maxBlock,visits(z));a.maxBinary=Math.max(a.maxBinary,visits(d));};
     add(group[Ks[j]].all);if(base.s==="ok"&&kind)add(group[Ks[j]][kind]);
    }
   };
   compare(t,t,20000n,100000n,true);
   for(let j=0;j<=hz*3;j++){
    if(j)t+=BigInt(Math.round((.8+.4*rnd())*1e6/hz));
    if(j%47===1){obs=t;bias=[F(.1),F(-.2),F(.3)];if(mixed&&j%94===1)bias=[F(3.4e38),0,0];}
    const w=[F(20*Math.sin(j*.031)),F(15*Math.cos(j*.017)),F(5*Math.sin(j*.071))];
    if(mixed&&j%113===0)w[0]=F(-3.4e38);
    const r={t,obs,bias,w,broken:mixed&&j%97===0};
    hs.forEach(h=>assert(h.push(e,r),"valid push"));
    if(j%71===0){
     for(const bad of [{...r,t:r.t},{...r,t:r.t+1n,w:[Infinity,0,0]},{...r,t:r.t+1n,obs:r.t+2n},{...r,t:r.t+1n,bias:[F(.7),0,0]}]){
      for(const h of hs){assert(!h.push(e,bad),"invalid push");all.rejectedPushes++;}
     }
    }
    if(j%3!==0)continue;
    const first=hs[0].get(hs[0].oldest()).t,span=t-first;
    const g=mixed?[500n,1000n,2000n,5000n,20000n][Math.floor(rnd()*5)]:20000n;
    const age=mixed?[1n,1000n,50000n,300000n][Math.floor(rnd()*4)]:1000000n;
    if(span>=100000n)compare(t-100000n,t,g,age,mixed&&j%2===0,"latest");
    if(span>=10000n)compare(t-10000n,t,g,age,mixed&&j%2===0,"short");
    const s=first+BigInt(Math.floor(rnd()*(Number(span)+1))),end=s+BigInt(Math.floor(rnd()*(Number(t-s)+1)));
    compare(s,end,g,age,true);compare(s,t,g,age,false);compare(s,s,g,age,true);
    if(j%33===0){compare(first-1n,t,g,age,true);compare(first,t+1n,g,age,true);compare(first,t,0n,age,true);}
   }
  }
 }
 return {all,stats};
})();
console.log(JSON.stringify(result,null,2));
