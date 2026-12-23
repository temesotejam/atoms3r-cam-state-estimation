// 074: single-owner transactional gyro propagation model. Node >=18.
'use strict';
const f=Math.fround, M=(a,b)=>f(f(a)*f(b)), A=(a,b)=>f(f(a)+f(b));
let checks=0, seed=74001;
function ok(x,msg){++checks;if(!x)throw Error(msg);}
function rand(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;}
const dot=(a,b)=>a.reduce((s,x,i)=>A(s,M(x,b[i])),0);
function mul(a,b){const [w,x,y,z]=a,[p,q,r,s]=b;
 return [dot([w,-x,-y,-z],[p,q,r,s]),dot([w,x,y,-z],[q,p,s,r]),dot([w,-x,y,z],[r,s,p,q]),dot([w,x,-y,z],[s,r,q,p])];}
function norm(q){const d=f(Math.sqrt(dot(q,q)));return d>0&&Number.isFinite(d)?q.map(x=>f(x/d)):null;}
function increment(v){const t=dot(v,v);
 if(!(t<=1))return null;
 // Horner coefficients of cos(sqrt(t)/2) and sin(sqrt(t)/2)/sqrt(t).
 const poly=(c)=>c.reduceRight((a,b)=>A(b,M(t,a)));
 const w=poly([1,-1/8,1/384,-1/46080,1/10321920]);
 const k=poly([1/2,-1/48,1/3840,-1/645120,1/185794560]);
 return [w,...v.map(x=>M(k,x))];}
const finite=a=>a.every(Number.isFinite);
const zero=()=>Array.from({length:12},()=>Array(12).fill(0));
function make(n,t=1000000n){
 let p=zero();for(let i=0;i<6;i++)p[i][i]=f(.01*(i+1));
 // Real clone augmentation creates singular, perfectly correlated P.
 for(let i=6;i<n;i++)for(let j=0;j<=i;j++)p[i][j]=p[j][i]=p[i%3][j<6?j:j%3];
 return {n,t,clock:t,epoch:1,revision:9,q:norm([.8,.1,.2,-.5]),b:[.03,-.02,.01],p};}
function copy(s){return {...s,q:s.q.slice(),b:s.b.slice(),p:s.p.map(r=>r.slice())};}
function same(a,b){return a.n===b.n&&a.t===b.t&&a.clock===b.clock&&a.epoch===b.epoch&&a.revision===b.revision&&a.q.every((x,i)=>Object.is(x,b.q[i]))&&a.b.every((x,i)=>Object.is(x,b.b[i]))&&a.p.every((r,i)=>r.every((x,j)=>Object.is(x,b.p[i][j])));}
function prepare(s,t,gyro,sg,sb,fail){
 if(![6,9,12].includes(s.n)||s.t!==s.clock||t<=s.t||t-s.t>20000n||!finite(gyro)||!finite(s.b)||!finite(s.q)||![sg,sb].every(x=>Number.isFinite(x)&&x>=0))return null;
 const dt=f(Number(t-s.t)*1e-6), v=gyro.map((x,i)=>M(f(x-s.b[i]),dt));
 const dq=increment(v);if(!dq||fail==='nominal')return null;
 const q=norm(mul(s.q,dq));if(!q||!finite(q))return null;
 // Synthetic well-formed block transition and diagonal discrete Q: NOT a retest of physical Q.
 // Deliberately isolate orchestration from 071/073 numerical kernels.
 if(fail==='transition')return null;
 const g=Array.from({length:3},(_,i)=>Array.from({length:6},(_,j)=>f(j===i?1:j===i+3?-dt:0)));
 if(fail==='noise')return null;
 const noise=Array.from({length:6},(_,i)=>f((i<3?sg:sb)*dt));
 if(!finite(noise))return null;
 return {q,g,noise,t};
}
// Model the existing two-phase block kernel: stage all affected entries then commit.
function block(s,c,fail){
 const {p,n}=s,{g,noise}=c;
 for(let i=0;i<12;i++)for(let j=i;j<12;j++)if(!Number.isFinite(p[i][j])||p[i][j]!==p[j][i]||(i===j&&p[i][j]<0)||((i>=n||j>=n)&&p[i][j]!==0))return false;
 const w=g.map(r=>Array.from({length:n},(_,j)=>dot(r,p.slice(0,6).map(x=>x[j]))));
 const tt=[],bb=[];
 for(let i=0;i<3;i++)for(let j=i;j<3;j++)tt.push([i,j,A(dot(w[i].slice(0,6),g[j]),i===j?noise[i]:0)]);
 for(let i=3;i<6;i++)for(let j=i;j<6;j++)bb.push([i,j,A(p[i][j],i===j?noise[i]:0)]);
 if(fail==='late')bb[bb.length-1][2]=Infinity;
 if(!w.every(finite)||![...tt,...bb].every(([i,j,x])=>Number.isFinite(x)&&(i!==j||x>=0)))return false;
 // First mutation occurs after the final failure branch.
 for(const [i,j,x] of [...tt,...bb])p[i][j]=p[j][i]=x;
 for(let i=0;i<3;i++)for(let j=3;j<n;j++)p[i][j]=p[j][i]=w[i][j];
 return true;
}
function step(s,t,gyro,sg,sb,fail=''){
 const c=prepare(s,t,gyro,sg,sb,fail);if(!c||!block(s,c,fail))return false;
 // Single-owner no-fail assignments. No callback or publication between these.
 s.q=c.q;s.t=c.t;s.clock=c.t;return true;
}
function refQ(q,v){const a=Math.hypot(...v), k=a?Math.sin(a/2)/a:.5;
 const [w,x,y,z]=q,[p,b,c,d]=[Math.cos(a/2),...v.map(x=>x*k)];
 const r=[w*p-x*b-y*c-z*d,w*b+x*p+y*d-z*c,w*c-x*d+y*p+z*b,w*d+x*c-y*b+z*p],l=Math.hypot(...r);
 return r.map(x=>x/l);}
function angle(a,b){const sign=a.reduce((s,x,i)=>s+x*b[i],0)<0?-1:1;return 4*Math.asin(Math.min(1,Math.hypot(...a.map((x,i)=>x-sign*b[i]))/2));}
function dense(s,c){const F=zero();for(let i=0;i<s.n;i++)F[i][i]=1;for(let i=0;i<3;i++)for(let j=0;j<6;j++)F[i][j]=c.g[i][j];
 const p=zero();for(let i=0;i<s.n;i++)for(let j=0;j<s.n;j++){let x=0;for(let k=0;k<s.n;k++)for(let l=0;l<s.n;l++)x+=F[i][k]*s.p[k][l]*F[j][l];p[i][j]=x+(i===j&&i<6?c.noise[i]:0);}return p;}
function run(){
 let maxAngle=0,maxCov=0,accepted=0,rejected=0,sequence=0;
 for(const n of [6,9,12])for(const du of [1000,2500,5000,20000])for(let i=0;i<100;i++){
  const s=make(n),before=copy(s),t=s.t+BigInt(du),axis=[rand()-.5,rand()-.5,rand()-.5],l=Math.hypot(...axis),theta=[0,.000001,.01,.1,.99][i%5];
  const gyro=axis.map((x,j)=>f(x/l*theta/(du*1e-6)+s.b[j]));
  const sg=f(1e-5),sb=f(1e-7),c=prepare(s,t,gyro,sg,sb,'');
  ok(c!==null,'prepare');
  const expected=dense(s,c),v=gyro.map((x,j)=>M(f(x-s.b[j]),f(du*1e-6)));
  ok(step(s,t,gyro,sg,sb),'success');accepted++;
  maxAngle=Math.max(maxAngle,angle(s.q,refQ(before.q,v)));
  for(let a=0;a<12;a++)for(let b=0;b<12;b++)maxCov=Math.max(maxCov,Math.abs(s.p[a][b]-expected[a][b]));
  ok(s.t===t&&s.clock===t&&s.revision===before.revision&&s.epoch===before.epoch&&s.n===n,'metadata');
  ok(s.b.every((x,j)=>x===before.b[j]),'bias');
  for(let a=6;a<n;a++)for(let b=6;b<n;b++)ok(s.p[a][b]===before.p[a][b],'frozen clone');
  for(const fail of ['nominal','transition','noise','late','duplicate','old','gap','gyro','rot','density','clock','asym','negative','inactive']){
   const z=copy(before);let tt=t,gg=gyro,ss=sg,bb=sb;
   if(fail==='duplicate')tt=z.t;if(fail==='old')tt=z.t-1n;if(fail==='gap')tt=z.t+20001n;
   if(fail==='gyro')gg=[NaN,0,0];if(fail==='rot')gg=[2000,0,0];if(fail==='density')ss=-1;
   if(fail==='clock')z.clock+=1n;if(fail==='asym')z.p[0][1]=.1;if(fail==='negative')z.p[0][0]=-.1;
   if(fail==='inactive'){if(n===12)continue;z.p[11][11]=1;}
   const snap=copy(z);ok(!step(z,tt,gg,ss,bb,fail),'must reject '+fail);ok(same(z,snap),'rollback '+fail);rejected++;
  }
 }
 for(const n of [6,9,12]){
  const s=make(n,9007199254740992n);let truth=s.q.slice();
  for(let i=0;i<2000;i++){
   const t=s.t+2500n,g=[f(.3*Math.sin(i*.01)),f(.6*Math.cos(i*.013)),.1];
   if(i%7===0){const b=copy(s);ok(!step(s,t,g,1e-5,1e-7,'late')&&same(s,b),'retry intact');}
   const v=g.map((x,j)=>M(f(x-s.b[j]),f(.0025)));
   truth=refQ(truth,v);ok(step(s,t,g,1e-5,1e-7),'sequence');sequence++;
  }
  maxAngle=Math.max(maxAngle,angle(s.q,truth));
  ok(s.t===9007199254740992n+5000000n&&s.t===s.clock,'64bit clock');
 }
 ok(maxAngle<.0001,'angle precision');ok(maxCov<1e-6,'covariance precision');
 // Two tempting wrong approaches: q first, or covariance first with fallible clock.
 const a=make(12),b=copy(a),c=prepare(a,a.t+5000n,[1,2,3],1e-5,1e-7,'');
 a.q=c.q;ok(!block(a,c,'late')&&!same(a,b),'q-first counterexample');
 const z=make(9),old=copy(z),d=prepare(z,z.t+5000n,[1,2,3],1e-5,1e-7,'');
 ok(block(z,d,'')&&!same(z,old)&&z.t===old.t,'P-first interrupted counterexample');
 const euler=norm([1,.5,0,0]),exact=refQ([1,0,0,0],[1,0,0]);
 return {accepted,rejected,sequence,checks,maxAngleRad:maxAngle,maxCovAbs:maxCov,eulerErrorRad:angle(euler,exact)};
}
const result=run();console.log(JSON.stringify(result));
