// #237: fixed physical-lag block preintegration experiment, FP64 JS, not production.
function experiment(){
 const check=(v,m)=>{if(!v)throw Error(m)};
 const add=(a,b)=>a.map((v,i)=>v+b[i]),scale=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
 const mul=(a,b)=>[a[0]*b[0]-dot(a.slice(1),b.slice(1)),...add(add(scale(a.slice(1),b[0]),scale(b.slice(1),a[0])),cross(a.slice(1),b.slice(1)))], conj=q=>[q[0],...scale(q.slice(1),-1)],unit=q=>scale(q,1/Math.hypot(...q)),rot=(q,v)=>{const h=scale(cross(q.slice(1),v),2);return add(v,add(scale(h,q[0]),cross(q.slice(1),h)))};
 const exp=v=>{const t=Math.hypot(...v);return [Math.cos(t/2),...scale(v,t?Math.sin(t/2)/t:.5)]};
 const zero=()=>({q:[1,0,0,0],j:[[0,0,0],[0,0,0],[0,0,0]]});
 const compose=(a,b)=>({q:unit(mul(a.q,b.q)),j:a.j.map((v,i)=>add(rot(conj(b.q),v),b.j[i]))});
 const step=(w,dt)=>{const v=scale(w,dt),s=dot(v,v),t=Math.sqrt(s),a=t<.2?.5+s*(-1/24+s/720):(1-Math.cos(t))/s,b=t<.2?1/6+s*(-1/120+s/5040):(t-Math.sin(t))/(s*t);return {q:unit(exp(v)),j:[0,1,2].map(i=>{const e=[0,0,0];e[i]=1;const c=cross(v,e);return scale(add(add(e,scale(c,-a)),scale(cross(v,c),b)),-dt)})}};
 const err=(a,b)=>{const q=mul(conj(a),b);return 2*Math.atan2(Math.hypot(...q.slice(1)),Math.abs(q[0]))*180/Math.PI};
 const db=[.3,-.4,0],correct=p=>unit(mul(p.q,exp(p.j.reduce((v,j,i)=>add(v,scale(j,db[i])),[0,0,0]))));
 const rows=[];
 for(const hz of [200,1000])for(const K of [4,8,16]){
  const N=Math.ceil(.1*hz/.8-1e-10), M=Math.ceil(N/K)+1,raw=Array(N),blocks=Array(M);let cur=zero(),head=0,time=0,seed=237;let n=0,rawN=0,partN=0,compN=0,maxPart=0,maxComp=0,maxQ=0,maxJ=0,maxB=0,maxExact=0,miss=0,reject=0;
  const get=i=>{const x=raw[(i-1)%N];return x?.id===i?x:null};
  function query(first,cut){if(first<Math.max(1,head-N+1)||first>head)return null;let p=zero(),i=first,part=0,comp=0;const x=get(i);if(!x||cut<x.start-1e-12||cut>=x.end)return null;
   if(cut>x.start+1e-12){p=compose(p,step(x.w,x.end-cut));part++;comp++;i++}
   while(i<=head){if((i-1)%K===0&&i+K-1<=head){const id=(i-1)/K,b=blocks[id%M];if(!b||b.id!==id)return null;p=compose(p,b.p);comp++;i+=K}
    else if((i-1)%K===0&&i+K-1>head){p=compose(p,cur);comp++;break}
    else{const x=get(i);if(!x)return null;p=compose(p,step(x.w,x.end-x.start));part++;comp++;i++}}
   return {p,part,comp}}
  for(let k=1;k<=hz*3;k++){seed=(Math.imul(seed,1664525)+1013904223)>>>0;const dt=(.8+.4*(seed>>>8)/16777216)/hz;const w=[20*Math.sin(time*8.3),18*Math.cos(time*5.1),12+10*Math.sin(time*3.7)];const start=time;time+=dt;head=k;raw[(k-1)%N]={id:k,start,end:time,w};cur=compose(cur,step(w,time-start));if(k%K===0){const id=k/K-1;blocks[id%M]={id,p:cur};cur=zero()}
   if(time<.1||k%3)continue;const cut=time-.1;let first=head;while(first>Math.max(1,head-N+1)&&get(first).start>cut)first--;const x=get(first);if(x.start>cut+1e-12){miss++;continue}
   const got=query(first,cut);check(got,"query");let ref=zero(),exact=zero();for(let i=first;i<=head;i++){const d=get(i),dt=d.end-Math.max(d.start,cut);ref=compose(ref,step(d.w,dt));exact=compose(exact,step(add(d.w,scale(db,-1)),dt))}
   const j=Math.hypot(...got.p.j.flatMap((v,i)=>add(v,scale(ref.j[i],-1))));const q=err(got.p.q,ref.q),b=err(correct(got.p),correct(ref)),e=err(correct(got.p),exact.q);
   check(q<1e-9&&j<1e-10&&b<1e-9,"composition");check(got.part<=K&&got.comp<=K+Math.ceil(N/K)+1,"budget");maxQ=Math.max(maxQ,q);maxJ=Math.max(maxJ,j);maxB=Math.max(maxB,b);maxExact=Math.max(maxExact,e);n++;rawN+=head-first+1;partN+=got.part;compN+=got.comp;maxPart=Math.max(maxPart,got.part);maxComp=Math.max(maxComp,got.comp);
   if(k>N){check(query(head-N,cut)===null,"stale");reject++}
   const full=Math.ceil(first/K)*K+1;if(full+K-1<=head){const id=(full-1)/K,slot=id%M,save=blocks[slot];blocks[slot]=null;check(query(first,cut)===null,"missing block");blocks[slot]=save;reject++}
  }
  check(!miss&&n>0,"coverage");rows.push({hz,K,N,M,n,miss,reject,rawMean:rawN/n,partialMean:partN/n,composeMean:compN/n,maxPart,maxComp,maxQ,maxJ,maxB,maxExact,denseBytes:60*(N+1),blockBytes:60*M+52});
 }
 return rows;
}
console.log(JSON.stringify(experiment(),null,2));
