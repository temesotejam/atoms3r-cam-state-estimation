'use strict';
// 058: fixed-size QR thought experiment, explicit f32 rounding. No device claim.
function run(){
const f=Math.fround, m=(a,b)=>f(a*b), add=(a,b)=>f(a+b), sub=(a,b)=>f(a-b);
const norm=(a)=>Math.hypot(...a), dot=(a,b)=>a.reduce((s,x,i)=>s+x*b[i],0);
let checks=0;function check(x,msg){if(!x)throw Error(msg);checks++;}
let seed=58001;function rnd(){seed=(Math.imul(1664525,seed)+1013904223)>>>0;return seed/4294967296;}
function make(scale, n=16){let a=[];for(let i=0;i<n;i++){let x=scale*((i%4-1.5)*.23+(rnd()-.5)*.03),y=scale*((Math.floor(i/4)-1.5)*.17+(rnd()-.5)*.03),fx=145,fy=152;
const rows=[[fx,0,-fx*x,-fx*x*y,fx*(1+x*x),-fx*y],[0,fy,-fy*y,-fy*(1+y*y),fy*x*y,fy*x]];
for(const r of rows){const b=dot(r,[.002,-.003,.001,.001,.002,-.001])+(rnd()-.5);a.push([...r,b].map(v=>f(v*Math.sqrt(12))));}}
return a;}
function extract(input,tol=1e-5){
const a=input.map(r=>r.slice()), n=a.length, perm=[0,1,2,3,4,5];
const cn=(j,k)=>{let s=0;for(let i=k;i<n;i++)s=add(s,m(a[i][j],a[i][j]));return f(Math.sqrt(s));};
const scaleN=Math.max(...[0,1,2].map(j=>cn(j,0))),scaleJ=Math.max(...[3,4,5].map(j=>cn(j,0)));
let rank=0, rotations=0;
for(let k=0;k<6;k++){
let p=k, best=cn(k,k);for(let j=k+1;j<(k<3?3:6);j++){const v=cn(j,k);if(v>best){best=v;p=j;}}
if(!(best>tol*(k<3?scaleN:scaleJ))){if(k<3)return {rank:-1};break;}
if(p!==k){for(const r of a)[r[k],r[p]]=[r[p],r[k]];[perm[k],perm[p]]=[perm[p],perm[k]];}
for(let i=k+1;i<n;i++){const x=a[k][k],y=a[i][k];if(y===0)continue;const h=f(Math.sqrt(add(m(x,x),m(y,y)))),c=f(x/h),s=f(y/h);
for(let j=k+1;j<7;j++){const u=a[k][j],v=a[i][j];a[k][j]=add(m(c,u),m(s,v));a[i][j]=sub(m(c,v),m(s,u));}
a[k][k]=h;a[i][k]=0;rotations++;}
if(k>=3)rank++;
}
let rows=[];for(let i=3;i<3+rank;i++){let r=[0,0,0,a[i][6]];for(let j=i;j<6;j++)r[perm[j]-3]=a[i][j];rows.push(r);}
return {rank,rows,rotations};
}
function reference(a){let q=[];for(let j=0;j<3;j++){let v=a.map(r=>r[j]);for(let t=0;t<2;t++)for(const u of q){let d=dot(u,v);v=v.map((x,i)=>x-d*u[i]);}const h=norm(v);if(h<1e-10)return null;q.push(v.map(x=>x/h));}
let cols=[];for(let j=3;j<7;j++){let v=a.map(r=>r[j]);for(const u of q){let d=dot(u,v);v=v.map((x,i)=>x-d*u[i]);}cols.push(v);}return a.map((_,i)=>cols.map(c=>c[i]));}
function info(rows){let v=[];for(let i=0;i<3;i++)for(let j=i;j<4;j++)v.push(rows.reduce((s,r)=>s+r[i]*r[j],0));return v;}
let results=[];for(const scale of [1,.1,.01,.001,.00001,0]){
let ranks={},maxError=0,maxAbs=0,maxRot=0,refNorm=0;
for(let k=0;k<200;k++){const a=make(scale,10+k%7),out=extract(a);ranks[out.rank]=(ranks[out.rank]||0)+1;
if(scale===0){check(out.rank===-1,"identical rays reject");continue;}
if(out.rank<0){check(scale<=.00001,"unexpected nuisance rejection");continue;}
const ref=info(reference(a)),got=info(out.rows),err=norm(got.map((v,i)=>v-ref[i]));maxError=Math.max(maxError,err/Math.max(norm(ref),1e-12));maxAbs=Math.max(maxAbs,err);refNorm=Math.max(refNorm,norm(ref));maxRot=Math.max(maxRot,out.rotations);
check(out.rank>=0&&out.rank<=3&&out.rotations<=171,"bounds");
check(out.rows.every(r=>r.every(Number.isFinite)),"finite");
if(scale>=.1)check(out.rank===3&&err/Math.max(norm(ref),1e-12)<.001,"full rank agreement");
}
results.push({scale,ranks,maxError,maxAbs,refNorm,maxRot});}
// Controlled exactly rank deficient rotation block: J0=N0, J1=known orthogonal direction, J2=2*J1.
let a=Array.from({length:32},(_,i)=>[i===0?10:0,i===1?10:0,i===2?10:0,i===0?10:0,i===3?2:0,i===3?4:0,i===3?3:0]);
let o=extract(a);check(o.rank===1,"rank one");let err=norm(info(o.rows).map((v,i)=>v-info(reference(a))[i]));check(err<1e-5,"rank one information");
a=a.map(r=>r.map((v,j)=>j===4||j===5?0:v));check(extract(a).rank===0,"rank zero");
let cancellation=[];for(const e of [.01,.001,.0001,.00001]){const exact=2*e*e;const j=[f(1+e),f(1-e)];const jj=add(m(j[0],j[0]),m(j[1],j[1])),nj=add(j[0],j[1]);const schur=sub(jj,f(m(nj,nj)/2));const direct=2*((j[0]-j[1])/2)**2;cancellation.push({e,exact,schur,direct});}
check(cancellation[2].schur===0&&cancellation[2].direct>0,"cancellation");
return {checks,results,cancellation,rankOneError:err};
}
console.log(JSON.stringify(run(),null,2));
