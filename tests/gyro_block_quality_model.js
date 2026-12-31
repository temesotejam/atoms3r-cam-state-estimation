// #239: synthetic block-quality preflight; no device or real timing.
// Run: node tests/gyro_block_quality_model.js
const result = (function main(){
 const F=Math.fround;
 const check=(v,msg)=>{if(!v)throw Error(msg)};
 // Quality ordering matches CloneThermalGyroHistory.
 const Q={none:0,fresh:1,stale:2,missing:3};
 const fail=(s,q=0)=>({s,n:0,q});
 const OK=(n,q)=>({s:"ok",n,q});
 const same=(a,b)=>a.s===b.s&&a.n===b.n&&a.q===b.q;
 const stats={};
 let seed=239; const rnd=()=>((seed=(Math.imul(seed,1664525)+1013904223)>>>0)/4294967296);
 function interval(r,lo,hi,maxGap,maxAge){
   const dt=r.hi-r.lo;
   if(r.broken||dt>maxGap)return fail("gap");
   const alpha=F(F((lo-r.lo)+(hi-r.lo))/F(2*dt));
   const q=!r.obs?Q.missing:hi-r.obs>maxAge?Q.stale:Q.fresh;
   const w=F(F(F(F(1-alpha)*r.a)+F(alpha*r.b))-r.bias);
   // Scalar adversarial rate; other axes zero. Mirrors the FP32 expression.
   if(!Number.isFinite(w))return fail("sample");
   return OK(1,q);
 }
 function make(N,K){
   const M=Math.ceil(N/K)+1,raw=Array(N),blocks=Array(M);
   let epoch=0,head=0,last=0,cur;
   const empty=()=>({maxDt:0,maxAge:0,missing:false,broken:false,invalid:false});
   const get=i=>raw[(i-1)%N];
   function reset(e,t){if(e<=epoch||!t)return false;epoch=e;head=0;last=t;cur=empty();return true;}
   function push(e,r){
     if(e!==epoch||r.lo!==last||r.hi<=last||r.obs>r.lo||r.obs<0)return false;
     const i=++head;last=r.hi;raw[(i-1)%N]={...r,id:i};
     cur.maxDt=Math.max(cur.maxDt,r.hi-r.lo);cur.broken||=r.broken;
     cur.missing||=!r.obs;if(r.obs)cur.maxAge=Math.max(cur.maxAge,r.hi-r.obs);
     cur.invalid||=interval(r,r.lo,r.hi,Number.MAX_SAFE_INTEGER,Number.MAX_SAFE_INTEGER).s==="sample";
     if(i%K===0){let b=i/K;blocks[(b-1)%M]={...cur,id:b,epoch};cur=empty();}
     return true;
   }
   const oldest=()=>Math.max(1,head-N+1);
   function range(e,s,t,g,a){
     if(!epoch||e!==epoch)return fail("epoch");
     if(!s||t<s||!g||g>20000||!a)return fail("time");
     if(!head)return fail("count");
     if(s<get(oldest()).lo)return fail("stale");
     if(t>last)return fail("wait");
     return null;
   }
   function scan(e,s,t,g,a,strict,c){
     const bad=range(e,s,t,g,a);if(bad)return bad;
     let reached=s,n=0,q=0;
     for(let i=oldest();i<=head&&reached<t;i++){
       const r=get(i);c.raw++;let lo=Math.max(s,r.lo),hi=Math.min(t,r.hi);
       if(hi<=lo)continue;
       if(lo!==reached)return fail("gap");
       const v=interval(r,lo,hi,g,a);if(v.s!=="ok")return v;
       reached=hi;n++;q=Math.max(q,v.q);
     }
     if(reached!==t)return fail("gap");
     return strict&&q>=Q.stale?fail("temperature",q):OK(n,q);
   }
   function fast(e,s,t,g,a,strict,c){
     const bad=range(e,s,t,g,a);if(bad)return bad;if(s===t)return OK(0,0);
     let l=oldest(),u=head;
     while(l<u){const m=l+Math.floor((u-l)/2);c.search++;if(get(m).hi>s)u=m;else l=m+1;}
     let n=0,q=0,reached=s,i=l;
     while(i<=head&&reached<t){
       const r=get(i); // first interval header also needed for alignment
       if(r.id!==i||r.lo>reached)return fail("gap");
       if((i-1)%K===0&&reached===r.lo&&i+K-1<=head&&get(i+K-1).hi<=t){
         const id=(i-1)/K+1,b=blocks[(id-1)%M];c.block++;
         if(b&&b.id===id&&b.epoch===epoch&&!b.broken&&!b.invalid&&b.maxDt<=g){
           n+=K;q=Math.max(q,b.missing?Q.missing:b.maxAge>a?Q.stale:Q.fresh);
           reached=get(i+K-1).hi;i+=K;continue;
         }
         // Suspect or missing summary: scan in chronological order to preserve
         // exact first failure (gap versus numeric sample). Never skip raw.
       }
       c.raw++;let hi=Math.min(t,r.hi);
       const v=interval(r,reached,hi,g,a);if(v.s!=="ok")return v;
       reached=hi;n++;q=Math.max(q,v.q);i++;
     }
     if(reached!==t)return fail("gap");
     return strict&&q>=Q.stale?fail("temperature",q):OK(n,q);
   }
   return {reset,push,scan,fast,get,oldest,get head(){return head},get last(){return last}};
 }
 for(const hz of [200,1000])for(const K of [4,8,16])for(const mixed of [false,true]){
   const N=hz===200?25:125,h=make(N,K),key=`${hz}/${K}/${mixed?"mixed":"nominal"}`;
   const z={queries:0,ok:0,temperature:0,gap:0,sample:0,other:0,scan:0,raw:0,block:0,search:0,maxFast:0,latestN:0,latestScan:0,latestFast:0};stats[key]=z;
   function compare(e,s,t,g,a,strict,latest=false){
     const c={raw:0},d={raw:0,search:0,block:0},v=h.scan(e,s,t,g,a,strict,c),w=h.fast(e,s,t,g,a,strict,d);
     check(same(v,w),JSON.stringify({key,e,s,t,g,a,strict,v,w}));
     z.queries++;z.scan+=c.raw;z.raw+=d.raw;z.block+=d.block;z.search+=d.search;
     const visits=d.raw+d.block+d.search;z.maxFast=Math.max(z.maxFast,visits);
     if(v.s==="ok")z.ok++;else if(v.s in z)z[v.s]++;else z.other++;
     if(latest&&v.s==="ok"){z.latestN++;z.latestScan+=c.raw;z.latestFast+=visits;}
   }
   for(let e=1;e<=2;e++){
     let t=1000000*e,obs=0,prev=0;check(h.reset(e,t),"reset");
     compare(e,t,t,20000,100000,true);
     for(let j=1;j<=hz*3;j++){
       const dt=Math.round((.8+.4*rnd())*1e6/hz),lo=t;t+=dt;
       if(j%47===0)obs=lo; // held temperature; initially missing
       let next=F(20*Math.sin(j*.031)),bias=F(.1);
       if(mixed&&j%113===0){next=-3.4e38;next=F(next);bias=F(3.4e38);}
       const broken=mixed&&j%97===0;
       check(h.push(e,{lo,hi:t,obs,a:prev,b:next,bias,broken}),"push");prev=next;
       if(j%3!==0)continue;
       const first=h.get(h.oldest()).lo,span=t-first;
       // Same 100ms physical lag, plus arbitrary intervals and zero-length.
       const g=mixed?[500,1000,2000,5000,20000][Math.floor(rnd()*5)]:20000;
       const age=mixed?[1,1000,50000,300000][Math.floor(rnd()*4)]:1000000;
       if(span>=100000)compare(e,t-100000,t,g,age,mixed&&j%2===0,true);
       for(let k=0;k<3;k++){
         let s=first+Math.floor(rnd()*(span+1)),end=s+Math.floor(rnd()*(t-s+1));
         if(k===1)end=t;if(k===2)end=s;
         compare(e,s,end,g,age,k!==1);
       }
       if(j%33===0){compare(e-1,first,t,g,age,true);compare(e,first-1,t,g,age,true);compare(e,first,t+1,g,age,true);compare(e,first,t,0,age,true);}
     }
   }
 }
 // Exact boundary: right partial can be fresh even when full interval stale.
 {const h=make(16,4);h.reset(1,100);for(let i=0;i<4;i++)h.push(1,{lo:100+10*i,hi:110+10*i,obs:100,a:1,b:1,bias:0,broken:false});
  const c=()=>({raw:0,search:0,block:0});
  check(h.fast(1,100,125,20,25,true,c()).s==="ok","partial endpoint fresh");
  check(h.fast(1,100,140,20,25,true,c()).s==="temperature","full stale");
 }
 return stats;
})();
console.log(JSON.stringify(result,null,2));
